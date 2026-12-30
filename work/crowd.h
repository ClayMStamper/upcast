// ---- Stream viewers ------------------------------------------------------------
// Viewers who chat drop into the stream as small LPC pixel characters (one look per
// username), walk around, stand on the Spotify card and the Standby card, fall off
// edges, and show their messages in speech bubbles.
// Chat comes from tiktok.h; art is in avatars\ (see avatars\CREDITS.txt).
#include <map>
#include <tuple>
#include <random>
#include <unordered_map>

// ---- Character art ------------------------------------------------------------
// avatars\manifest.txt lists recolor palettes and LPC layers (walk sheets, 9 frames x
// 4 directions of 64 px). A username hashes to a body, hair, clothes and colors.
// Each layer's other animations sit next to its walk.png and are packed into one atlas.
constexpr int cell=64,atlasW=576,atlasH=1088;
enum AnimId{AWalk,AIdle,ASit,AEmote,ASpell,ASlash,AHurt};
struct AnimRect{const wchar_t* file;int x,y,frames,rows;};
const AnimRect animRects[]={{L"walk",0,0,9,4},{L"idle",0,256,2,4},{L"sit",128,256,3,4},{L"emote",320,256,3,4},
    {L"spellcast",0,512,7,4},{L"slash",0,768,6,4},{L"hurt",0,1024,6,1}};
struct Palette{std::wstring name;std::vector<uint32_t> colors;};
// One layer of an item for one body. Files: <dir><anim>.png, or <dir><anim>/<variant>.png.
struct Layer{std::wstring item,sex,material,dir;int z;unsigned anims;std::vector<std::wstring> variants;};
// An archetype (knight, wizard, orc...): a username hashes to one, then to one option per slot.
struct LookSlot{std::wstring key,sex;std::vector<std::wstring> options;};
struct LookKind{std::wstring name;int weight;std::vector<std::wstring> sexes,skins;std::vector<LookSlot> slots;};
std::map<std::wstring,std::vector<Palette>> palettes;
std::map<std::wstring,std::vector<Layer>> itemLayers;
std::vector<LookKind> lookKinds;
// Decoded art sheets, shared by every character that wears them. Capped: the art set decodes
// to several hundred MB, and a long stream with many viewers would otherwise keep it all.
struct CachedSheet{std::vector<uint32_t> px;ULONGLONG used=0;};
std::map<std::wstring,CachedSheet> sheetCache;
size_t sheetBytes=0;ULONGLONG sheetUses=0;
constexpr size_t sheetCacheCap=96u<<20;
// Called before a character is built (never during: its sheets are in use until it's done).
void trimSheets(size_t cap=sheetCacheCap){
    while(sheetBytes>cap&&!sheetCache.empty()){
        auto oldest=sheetCache.begin();
        for(auto it=sheetCache.begin();it!=sheetCache.end();++it)if(it->second.used<oldest->second.used)oldest=it;
        sheetBytes-=oldest->second.px.size()*4;sheetCache.erase(oldest);
    }
}
bool artLoaded=false,artMissing=false;
std::wstring artFolder(){return exeFolder()+L"\\avatars";}
std::vector<std::wstring> splitBy(const std::wstring& s,wchar_t c){
    std::vector<std::wstring> out;size_t a=0;
    for(;;){size_t e=s.find(c,a);out.push_back(s.substr(a,e==std::wstring::npos?std::wstring::npos:e-a));if(e==std::wstring::npos)break;a=e+1;}
    return out;
}
void loadArtManifest(){
    if(artLoaded)return;
    artLoaded=true;
    FILE* f=_wfopen((artFolder()+L"\\manifest.txt").c_str(),L"rb");
    if(!f){artMissing=true;return;}
    std::string all;char b[8192];size_t n;
    while((n=fread(b,1,sizeof(b),f))>0)all.append(b,n);
    fclose(f);
    size_t a=0;
    while(a<all.size()){
        size_t e=all.find('\n',a);if(e==std::string::npos)e=all.size();
        std::string line=all.substr(a,e-a);a=e+1;
        std::vector<std::wstring> p;size_t s=0;
        while(s<line.size()){while(s<line.size()&&isspace((unsigned char)line[s]))s++;size_t t=s;while(t<line.size()&&!isspace((unsigned char)line[t]))t++;if(t>s)p.push_back(fromUtf8(line.substr(s,t-s)));s=t;}
        if(p.empty())continue;
        if(p.size()>=4&&p[0]==L"PAL"){
            Palette pal{p[2],{}};
            for(size_t i=3;i<p.size();i++)pal.colors.push_back((uint32_t)wcstoul(p[i].c_str()+1,nullptr,16));
            palettes[p[1]].push_back(pal);
        }else if(p.size()>=8&&p[0]==L"ITEM"){
            Layer l{p[1],p[2],p[4],p[5],_wtoi(p[3].c_str()),0,{}};
            for(auto& name:splitBy(p[6],L','))for(int i=0;i<(int)std::size(animRects);i++)if(name==animRects[i].file)l.anims|=1u<<i;
            if(p[7]!=L"-")l.variants=splitBy(p[7],L',');
            itemLayers[l.item].push_back(l);
        }else if(p.size()>=5&&p[0]==L"LOOK"){
            LookKind k{p[1],std::max(1,_wtoi(p[2].c_str())),splitBy(p[3],L','),splitBy(p[4],L','),{}};
            for(size_t i=5;i<p.size();i++){
                auto eq=p[i].find(L'=');if(eq==std::wstring::npos)continue;
                LookSlot slot;slot.key=p[i].substr(0,eq);
                auto colon=slot.key.find(L':');
                if(colon!=std::wstring::npos){slot.sex=slot.key.substr(colon+1);}
                slot.options=splitBy(p[i].substr(eq+1),L'|');
                k.slots.push_back(slot);
            }
            lookKinds.push_back(k);
            picks::words.push_back({k.name,k.name});
        }else if(p.size()>=3&&p[0]==L"WORDS"){
            for(size_t i=2;i<p.size();i++)picks::words.push_back({p[i],p[1]});
        }
    }
    if(itemLayers[L"body"].empty()||palettes[L"body"].empty()||lookKinds.empty())artMissing=true;
}
// Straight-alpha BGRA pixels of one sheet, decoded once. Empty when missing.
const std::vector<uint32_t>* sheet(const std::wstring& path,int sheetW,int sheetH){
    auto it=sheetCache.find(path);
    if(it!=sheetCache.end()){it->second.used=++sheetUses;return it->second.px.empty()?nullptr:&it->second.px;}
    auto& entry=sheetCache[path];entry.used=++sheetUses;
    auto& px=entry.px;
    if(!wic&&FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(wic.put()))))return nullptr;
    std::wstring file=artFolder()+L"\\"+path;
    for(auto& c:file)if(c==L'/')c=L'\\';
    if(GetFileAttributesW(file.c_str())==INVALID_FILE_ATTRIBUTES)return nullptr;
    com_ptr<IWICBitmapDecoder> decoder;com_ptr<IWICBitmapFrameDecode> frame;com_ptr<IWICFormatConverter> convert;
    if(FAILED(wic->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,decoder.put())))return nullptr;
    if(FAILED(decoder->GetFrame(0,frame.put()))||FAILED(wic->CreateFormatConverter(convert.put())))return nullptr;
    if(FAILED(convert->Initialize(frame.get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return nullptr;
    UINT w=0,h=0;convert->GetSize(&w,&h);
    if((int)w!=sheetW||(int)h!=sheetH)return nullptr;
    std::vector<uint32_t> tmp(sheetW*sheetH);
    if(FAILED(convert->CopyPixels(nullptr,sheetW*4,(UINT)tmp.size()*4,(BYTE*)tmp.data())))return nullptr;
    px=std::move(tmp);sheetBytes+=px.size()*4;
    return &px;
}
uint32_t nameHash(const std::wstring& s,const wchar_t* salt){
    uint32_t h=2166136261u;
    for(auto t:{std::wstring(salt),s})for(wchar_t c:t){h^=(uint32_t)c;h*=16777619u;}
    h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;
    return h;
}
const Palette* paletteNamed(const std::wstring& mat,const std::wstring& name){
    for(auto& p:palettes[mat])if(p.name==name)return &p;
    return nullptr;
}
// Whether a head option is the one asked for: "heads_wolf" is heads_wolf_male and _female.
bool headMatches(const std::wstring& option,const std::wstring& head){return option==head||option.rfind(head+L"_",0)==0;}
// The archetype (knight, orc...) a username gets: the one they asked for in chat (with its
// head, if they named one), else by weight.
const LookKind* lookKindOf(const std::wstring& id,std::wstring* head=nullptr){
    std::wstring style=chosenStyle(id);
    if(!style.empty()){
        auto colon=style.find(L':');std::wstring name=style.substr(0,colon);
        for(auto& k:lookKinds)if(k.name==name){if(head&&colon!=std::wstring::npos)*head=style.substr(colon+1);return &k;}
    }
    int total=0;for(auto& k:lookKinds)total+=k.weight;
    int pickAt=int(nameHash(id,L"look")%std::max(1,total));
    const LookKind* kind=&lookKinds[0];
    for(auto& k:lookKinds){if(pickAt<k.weight){kind=&k;break;}pickAt-=k.weight;}
    return kind;
}
// The body for a username: by name, unless the head they asked for only comes on the other one.
std::wstring sexOf(const LookKind& kind,const std::wstring& id,const std::wstring& head){
    std::wstring sex=kind.sexes[nameHash(id,L"sex")%kind.sexes.size()];
    if(head.empty())return sex;
    auto has=[&](const std::wstring& body){
        for(auto& s:kind.slots)if(s.key.substr(0,s.key.find(L':'))==L"head"&&(s.sex.empty()||s.sex==body))
            for(auto& o:s.options)if(headMatches(o,head))return true;
        return false;
    };
    if(!has(sex))for(auto& other:kind.sexes)if(has(other))return other;
    return sex;
}
// Look name and body for a username, without building the art (the voice uses this).
void lookOf(const std::wstring& id,std::wstring& kind,std::wstring& sex){
    loadArtManifest();
    if(artMissing||lookKinds.empty()){kind=L"casual";sex=nameHash(id,L"sex")%2?L"female":L"male";return;}
    std::wstring head;const LookKind* k=lookKindOf(id,&head);
    kind=k->name;sex=sexOf(*k,id,head);
}
// Builds a premultiplied 576x1088 atlas of every animation for this username.
// cannot: animations some worn layer lacks (the character avoids those poses).
std::vector<uint32_t> buildLook(const std::wstring& id,unsigned& cannot){
    std::vector<uint32_t> out;cannot=0;
    loadArtManifest();
    trimSheets();
    if(artMissing)return out;
    std::wstring head;const LookKind* kind=lookKindOf(id,&head);
    std::wstring sex=sexOf(*kind,id,head);
    const Palette* skin=paletteNamed(L"body",kind->skins[nameHash(id,L"skin")%kind->skins.size()]);
    if(!skin&&!palettes[L"body"].empty())skin=&palettes[L"body"][0];
    auto pickFrom=[&](const wchar_t* mat,const std::wstring& salt)->const Palette*{
        auto& list=palettes[mat];return list.empty()?nullptr:&list[nameHash(id,salt.c_str())%list.size()];
    };
    const Palette* hairColor=pickFrom(L"hair",L"haircolor");
    const Palette* metal=pickFrom(L"metal",L"metal");
    struct Use{const Layer* layer;const Palette* to;std::wstring variant;bool worn;};
    std::vector<Use> use;
    auto add=[&](const std::wstring& item,const std::wstring& slot){
        auto it=itemLayers.find(item);if(it==itemLayers.end())return;
        bool held=slot==L"weapon"||slot==L"shield"||slot==L"cape"||slot==L"back"||slot==L"tail";
        for(auto& l:it->second){
            if(l.sex!=sex)continue;
            Use u{&l,nullptr,L"",!held};
            if(l.material==L"body")u.to=skin;
            else if(l.material==L"hair")u.to=hairColor;
            else if(l.material==L"metal")u.to=metal;
            else if(l.material==L"cloth"){
                u.to=pickFrom(L"cloth",slot+L"color");
                if(slot==L"shirt"&&u.to&&(u.to->name==L"tan"||u.to->name==L"leather"))u.to=pickFrom(L"cloth",L"shirt2");
            }else if(l.material==L"wood")u.to=pickFrom(L"wood",slot+L"wood");
            // The art list calls the skull "cloth", so it takes a random shirt color: a skeleton asked for stays bone.
            if(!head.empty()&&item==L"heads_skeleton")u.to=nullptr;
            if(!l.variants.empty())u.variant=l.variants[nameHash(id,(slot+L"var").c_str())%l.variants.size()];
            use.push_back(u);
        }
    };
    add(L"body",L"body");
    // Slots: a body-specific entry ("head:male") wins over a general one ("head").
    std::map<std::wstring,const LookSlot*> chosen;
    for(auto& s:kind->slots){
        std::wstring base=s.key.substr(0,s.key.find(L':'));
        if(!s.sex.empty()&&s.sex!=sex)continue;
        if(!s.sex.empty()||!chosen.count(base))chosen[base]=&s;
    }
    for(auto& [base,s]:chosen){
        std::vector<std::wstring> asked;
        if(base==L"head"&&!head.empty())for(auto& option:s->options)if(headMatches(option,head))asked.push_back(option);
        auto& from=asked.empty()?s->options:asked;
        auto& o=from[nameHash(id,base.c_str())%from.size()];
        if(o!=L"-")add(o,base);
    }
    std::stable_sort(use.begin(),use.end(),[](const Use& a,const Use& b){return a.layer->z<b.layer->z;});
    out.assign(atlasW*atlasH,0);
    auto fileFor=[&](const Use& u,const wchar_t* anim){
        std::wstring p=u.layer->dir+anim;
        return u.variant.empty()?p+L".png":p+L"/"+u.variant+L".png";
    };
    for(auto& u:use){
        const auto& base=palettes[u.layer->material];
        const Palette* from=base.empty()?nullptr:&base[0];
        std::unordered_map<uint32_t,uint32_t> recolor;   // most sheets reuse a handful of colors
        // Copy one 64 px cell, recolored, over what is already in the atlas.
        auto paint=[&](const std::vector<uint32_t>& src,int srcW,int sx,int sy,int dx,int dy){
            for(int yy=0;yy<cell;yy++)for(int xx=0;xx<cell;xx++){
                uint32_t p=src[(sy+yy)*srcW+sx+xx];uint32_t a=p>>24;
                if(!a)continue;
                uint32_t rgb=p&0xffffff;
                if(u.to&&from&&u.variant.empty()){
                    auto known=recolor.find(rgb);
                    if(known!=recolor.end())rgb=known->second;
                    else{
                        uint32_t orig=rgb;
                        int r=(rgb>>16)&255,g=(rgb>>8)&255,b=rgb&255;
                        for(size_t c=0;c<from->colors.size()&&c<u.to->colors.size();c++){
                            uint32_t k=from->colors[c];
                            if(abs(int((k>>16)&255)-r)<=1&&abs(int((k>>8)&255)-g)<=1&&abs(int(k&255)-b)<=1){rgb=u.to->colors[c];break;}
                        }
                        recolor[orig]=rgb;
                    }
                }
                // Premultiply, then "over" the layers below.
                uint32_t r=((rgb>>16)&255)*a/255,g=((rgb>>8)&255)*a/255,b=(rgb&255)*a/255;
                uint32_t& d=out[(dy+yy)*atlasW+dx+xx];uint32_t inv=255-a;
                uint32_t oa=a+((d>>24)*inv)/255,orr=r+(((d>>16)&255)*inv)/255,og=g+(((d>>8)&255)*inv)/255,ob=b+((d&255)*inv)/255;
                d=(oa<<24)|(orr<<16)|(og<<8)|ob;
            }
        };
        const std::vector<uint32_t>* walkSheet=(u.layer->anims&1u)?sheet(fileFor(u,L"walk"),576,256):nullptr;
        const std::vector<uint32_t>* idleSheet=(u.layer->anims&(1u<<AIdle))?sheet(fileFor(u,L"idle"),128,256):nullptr;
        for(int ai=0;ai<(int)std::size(animRects);ai++){
            auto& an=animRects[ai];
            int sw=an.frames*cell,sh=an.rows*cell;
            const std::vector<uint32_t>* src=(u.layer->anims&(1u<<ai))?sheet(fileFor(u,an.file),sw,sh):nullptr;
            if(src){
                for(int r=0;r<an.rows;r++)for(int fr=0;fr<an.frames;fr++)paint(*src,sw,fr*cell,r*cell,an.x+fr*cell,an.y+r*cell);
                continue;
            }
            // Missing: standing still and "ta-da" reuse a standing frame; other poses
            // either hide the layer (held things) or are avoided by this character.
            if(ai==AIdle&&walkSheet){
                for(int r=0;r<4;r++)for(int fr=0;fr<an.frames;fr++)paint(*walkSheet,576,0,r*cell,an.x+fr*cell,an.y+r*cell);
                continue;
            }
            if(ai==AEmote&&!u.worn&&(idleSheet||walkSheet)){
                for(int r=0;r<4;r++)for(int fr=0;fr<an.frames;fr++)
                    paint(idleSheet?*idleSheet:*walkSheet,idleSheet?128:576,0,r*cell,an.x+fr*cell,an.y+r*cell);
                continue;
            }
            if(u.worn)cannot|=1u<<ai;
        }
    }
    return out;
}

// ---- Walkers --------------------------------------------------------------------
enum Mode{Falling,Standing,Walking};
// What a character is doing besides walking around: chat commands, fights, cheering.
enum Act{ActNone,ActWave,ActDance,ActSit,ActCheer,ActAir,ActFlip,ActFight,ActFought,ActHurt,ActLeap};   // ActLeap: a jump onto a platform (props.h)
// ---- Characters are built on their own thread: a new outfit decodes art from disk (up to
// ~150 ms), which on the drawing thread would freeze the stream for a few frames. A viewer
// appears once their character is ready (usually within a frame or two).
void requestsLookReady(const std::wstring& id,const std::vector<uint32_t>& px);   // requests.h
namespace look_detail{
    struct Done{std::wstring id;std::vector<uint32_t> px;unsigned cannot=0;std::wstring style;};
    std::mutex lock;std::deque<std::wstring> jobs;std::set<std::wstring> queued;
    std::vector<Done> done;HANDLE wake=nullptr;
}
void requestLook(const std::wstring& id){
    using namespace look_detail;
    loadArtManifest();   // read here, once, so the builder thread only ever reads it
    std::lock_guard<std::mutex> hold(lock);
    if(!wake){
        wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        std::thread([]{
            init_apartment(apartment_type::multi_threaded);
            SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
            for(;;){
                WaitForSingleObject(wake,INFINITE);
                for(;;){
                    std::wstring next;
                    // No longer "queued" once started: a new choice made meanwhile gets its own build.
                    {std::lock_guard<std::mutex> h(lock);if(jobs.empty())break;next=jobs.front();jobs.pop_front();queued.erase(next);}
                    Done d{next};d.style=chosenStyle(next);d.px=buildLook(next,d.cannot);
                    std::lock_guard<std::mutex> h(lock);if(done.size()<64)done.push_back(std::move(d));
                }
            }
        }).detach();
    }
    if(queued.insert(id).second){jobs.push_back(id);SetEvent(wake);}
}
std::vector<look_detail::Done> takeLooks(){
    std::lock_guard<std::mutex> hold(look_detail::lock);
    std::vector<look_detail::Done> got;got.swap(look_detail::done);return got;
}
struct Walker{
    std::wstring id,name,said;
    std::vector<uint32_t> look;com_ptr<ID2D1Bitmap> picture;
    float x=0,y=0,vx=0,vy=0;int dir=1;Mode mode=Falling;
    float timer=0,anim=0,squash=0,fade=0;
    bool leaving=false,turnAtEdge=true,test=false,dropping=true;
    float tagTop=0,headY=0;
    bool held=false;float grabX=0,grabY=0,throwX=0,throwY=0,tilt=0;ULONGLONG movedAt=0;
    ULONGLONG saidAt=0,saidFor=0,active=0;
    int act=ActNone,phase=0,tries=0;float actT=0,actLen=0;std::wstring foe;bool wins=false;
    float fromX=0,fromY=0,toX=0,toY=0,arc=0;   // a fight leap: a set arc that lands beside the target
    std::wstring queued,queuedArg;        // a command that waits until they land
    int gifted=0;ULONGLONG glowUntil=0;   // diamonds sent this visit; gold glow after a gift
    uint32_t seed=0;
    unsigned cannot=0;   // poses this outfit has no art for (see buildLook)
    std::wstring worn;   // the chosen style their art was drawn with
    ULONGLONG talkUntil=0;   // speaking a text-to-speech line
    ULONGLONG nextClimb=0;   // no second climb attempt right away
    // Platforms and objects (props.h): the piece they sit at, the one they're on their way to (and
    // where: a spot, or a share of its width while jumping), trampoline bounces left, when to play next.
    int perch=0,goal=0,bounces=0;float goalX=0;ULONGLONG nextPlay=0;
    int onKey=-1;float onLeft=0,onRight=0,onTop=0;   // the surface they stand on, as it was last frame
};
std::vector<Walker> crowd;
std::mt19937 dice{(unsigned)nowMs()};
float roll(float a,float b){return std::uniform_real_distribution<float>(a,b)(dice);}
size_t crowdShown=0;
com_ptr<IDWriteTextFormat> nameFont,bubbleFont,floatFont;float crowdFontsFor=0;
float crowdScale(){return 2.f*W/1080.f*viewersSize/100.f;}   // screen pixels per art pixel
float fxk(){return W/1080.f;}
Walker* findWalker(const std::wstring& id){
    if(id.empty())return nullptr;
    for(auto& w:crowd)if(w.id==id&&!w.leaving)return &w;
    return nullptr;
}
std::wstring lower(std::wstring s){for(auto& c:s)c=towlower(c);return s;}
void say(Walker& w,const std::wstring& text){
    std::wstring t=text.substr(0,90);
    if(text.size()>90)t+=L"…";
    w.said=t;w.saidAt=nowMs();w.saidFor=std::min<ULONGLONG>(9000,3800+70*t.size());
    w.active=w.saidAt;
}
void hop(Walker& w,float height){
    if(w.mode==Falling)return;
    float g=2600.f*W/1080.f;
    w.vy=-sqrtf(2*g*height);w.vx=0;w.mode=Falling;
}

// ---- Effects: hearts, coins, confetti, music notes, sparks, floating text ------
enum BitKind{BHeart,BCoin,BConfetti,BNote,BSpark};
struct Bit{int kind;float x,y,vx,vy,life,size;uint32_t color;float age=0,rot=0,spin=0,phase=0;int bounces=0;};
std::vector<Bit> bits;
struct Floater{std::wstring text,id;float x,y;uint32_t color;float age=0,life=2.4f;};
std::vector<Floater> floaters;
com_ptr<ID2D1PathGeometry> heartShape;
com_ptr<ID2D1Bitmap> crownArt[2];
void addBit(const Bit& b){if(bits.size()<520)bits.push_back(b);}
uint32_t anyOf(std::initializer_list<uint32_t> c){return c.begin()[dice()%c.size()];}
float safeLeft(){return phoneSafe?roundf(W*phoneInset):0;}
void heartsAt(float x,float y,int n){
    float k=fxk();
    for(int i=0;i<n;i++){
        Bit b{BHeart,x+roll(-16,16)*k,y-roll(0,12)*k,roll(-25,25)*k,-roll(120,200)*k,roll(1.6f,2.4f),roll(15,25)*k,anyOf({0xff3b6b,0xff5c8a,0xff7aa2,0xe8264f})};
        b.phase=roll(0,6.3f);b.age=-i*.11f;addBit(b);
    }
}
void noteAt(float x,float y){
    float k=fxk();
    Bit b{BNote,x,y,roll(-20,20)*k,-roll(90,140)*k,roll(1.3f,1.8f),roll(17,23)*k,anyOf({0x5ef5e8,0xffffff,0xffd34d,0xff7aa2})};
    b.phase=roll(0,6.3f);addBit(b);
}
void coinsBurst(float x,float y,int n){
    float k=fxk();
    for(int i=0;i<n;i++){
        Bit b{BCoin,x+roll(-8,8)*k,y,roll(-280,280)*k,-roll(520,950)*k,roll(3.5f,4.5f),roll(9,13)*k,0xf7b82c};
        b.rot=roll(0,6.3f);b.spin=roll(8,15);b.age=-i*.025f;addBit(b);
    }
}
void coinRain(int n){
    float k=fxk(),l=safeLeft();
    for(int i=0;i<n;i++){
        Bit b{BCoin,roll(l+14*k,W-l-14*k),-roll(10,700)*k,roll(-40,40)*k,roll(150,450)*k,roll(4.5f,5.5f),roll(9,13)*k,0xf7b82c};
        b.rot=roll(0,6.3f);b.spin=roll(8,15);addBit(b);
    }
}
uint32_t confettiColor(){return anyOf({0x5ef5e8,0xff5c8a,0xffd34d,0x7c8cff,0x6ee07a,0xffffff,0xff9f43});}
void confettiBurst(float x,float y,int n){
    float k=fxk();
    for(int i=0;i<n;i++){
        float a=roll(-3.0f,-.14f),v=roll(260,880)*k;
        Bit b{BConfetti,x,y,cosf(a)*v,sinf(a)*v,roll(3.f,4.4f),roll(9,15)*k,confettiColor()};
        b.rot=roll(0,360);b.spin=roll(-520,520);b.phase=roll(0,6.3f);addBit(b);
    }
}
void confettiRain(int n){
    float k=fxk(),l=safeLeft();
    for(int i=0;i<n;i++){
        Bit b{BConfetti,roll(l,W-l),-roll(10,900)*k,roll(-60,60)*k,roll(60,220)*k,roll(7.f,9.f),roll(9,15)*k,confettiColor()};
        b.rot=roll(0,360);b.spin=roll(-520,520);b.phase=roll(0,6.3f);addBit(b);
    }
}
void sparks(float x,float y,int n,uint32_t color=0xffe27a){
    float k=fxk();
    for(int i=0;i<n;i++){
        float a=roll(0,6.283f),v=roll(160,420)*k;
        Bit b{BSpark,x,y,cosf(a)*v,sinf(a)*v,roll(.35f,.6f),roll(7,12)*k,i%3?color:0xffffff};
        b.rot=roll(0,90);b.spin=roll(-300,300);addBit(b);
    }
}
void floatText(const std::wstring& id,const std::wstring& text,uint32_t color){
    floaters.push_back({text,id,W/2.f,H*.3f,color});
    if(floaters.size()>12)floaters.erase(floaters.begin());
}

// ---- Chat commands ---------------------------------------------------------------
// "!dance" -> "dance". Aliases share a move. Empty when the message is not a command.
std::wstring commandOf(const std::wstring& text,std::wstring& arg){
    size_t a=text.find_first_not_of(L" \t");
    if(a==std::wstring::npos||(text[a]!=L'!'&&text[a]!=L'\xff01'))return L"";
    size_t e=text.find_first_of(L" \t",a);
    std::wstring word=lower(text.substr(a+1,e==std::wstring::npos?std::wstring::npos:e-a-1));
    arg=e==std::wstring::npos?L"":text.substr(e+1);
    static const std::pair<const wchar_t*,const wchar_t*> names[]={{L"jump",L"jump"},{L"hop",L"jump"},{L"dance",L"dance"},{L"party",L"dance"},
        {L"wave",L"wave"},{L"hi",L"wave"},{L"hello",L"wave"},{L"sit",L"sit"},{L"flip",L"flip"},{L"backflip",L"flip"},
        {L"fight",L"fight"},{L"punch",L"fight"},{L"cheer",L"cheer"},{L"yay",L"cheer"}};
    for(auto& n:names)if(word==n.first)return n.second;
    return L"";
}
bool busy(const Walker& w){return w.act==ActFight||w.act==ActFought||w.act==ActHurt;}
void startFight(Walker& w,const std::wstring& arg){
    std::wstring want=lower(arg);
    auto at=want.find_first_not_of(L" @");want=at==std::wstring::npos?L"":want.substr(at);
    auto sp=want.find_first_of(L" \t");if(sp!=std::wstring::npos)want.resize(sp);
    std::vector<Walker*> others;
    for(auto& o:crowd)if(&o!=&w&&!o.leaving&&!o.held&&!busy(o))others.push_back(&o);
    Walker* t=nullptr;
    if(!want.empty()){
        for(auto o:others)if(lower(o->id)==want||lower(o->name)==want){t=o;break;}
        if(!t&&want.size()>=3)for(auto o:others)if(lower(o->id).find(want)==0||lower(o->name).find(want)==0){t=o;break;}
    }else if(!others.empty())t=others[dice()%others.size()];   // "!fight" alone picks someone
    w.act=ActFight;w.actT=0;w.tries=0;w.mode=Standing;
    if(!t){w.phase=2;w.actLen=1.3f;w.foe.clear();return;}      // nobody to fight: shadowbox
    w.phase=0;w.actLen=9;w.foe=t->id;w.wins=roll(0,1)<.5f;
    t->act=ActFought;t->actT=0;t->actLen=7;t->foe=w.id;t->phase=0;
    if(t->mode==Walking)t->mode=Standing;
}
void startAct(Walker& w,const std::wstring& cmd,const std::wstring& arg){
    w.active=nowMs();
    if(w.held||w.leaving)return;
    if(w.mode==Falling||w.dropping){w.queued=cmd;w.queuedArg=arg;return;}
    if(busy(w))return;
    float sc=crowdScale(),g=2600.f*W/1080.f;
    w.actT=0;w.phase=0;w.mode=Standing;w.timer=roll(.6f,1.6f);w.act=ActNone;
    if(cmd==L"jump"){w.act=ActAir;hop(w,64*sc);}
    else if(cmd==L"flip"){w.act=ActFlip;hop(w,58*sc);w.actLen=2*sqrtf(2*58*sc/g);}
    else if(cmd==L"dance"){w.act=ActDance;w.actLen=4.8f;}
    else if(cmd==L"wave"){w.act=ActWave;w.actLen=2.4f;}
    else if(cmd==L"sit"){if(w.cannot&(1u<<ASit)){w.act=ActWave;w.actLen=2.4f;}else{w.act=ActSit;w.actLen=16;}}
    else if(cmd==L"cheer"){w.act=ActCheer;w.actLen=2;}
    else if(cmd==L"fight")startFight(w,arg);
}
void cheerAll(const wchar_t* cmd){for(auto& w:crowd)if(!w.leaving&&!w.held)startAct(w,cmd,L"");}

// Who goes first when there are too many: one held by the mouse last, then gifters, then whoever was quiet longest.
Walker* quietestViewer(){
    Walker* q=nullptr;
    auto rank=[](const Walker& w){return std::make_tuple(w.held,w.gifted>0,w.active);};
    for(auto& w:crowd)if(!w.leaving&&(!q||rank(w)<rank(*q)))q=&w;
    return q;
}
// Keep at most viewersMax characters on screen (room: places to free for newcomers).
// Runs live as the Max characters slider moves: the extras fade out, quietest first.
void trimCrowd(int room=0){
    int live=0;for(auto& w:crowd)live+=!w.leaving;
    for(;live+room>viewersMax&&live>0;live--){Walker* q=quietestViewer();if(!q)break;q->leaving=true;}
    dirty=true;
}
void dropViewer(const std::wstring& id,const std::wstring& name,const std::wstring& text,bool test,bool bounce=true){
    for(auto& w:crowd)if(w.id==id&&!w.leaving){
        if(!text.empty())say(w,text);
        if(bounce&&!w.act)hop(w,18*crowdScale());
        w.active=nowMs();
        return;
    }
    trimCrowd(1);   // make room for the newcomer
    Walker w;
    w.id=id;w.name=name.empty()?id:name;
    if(w.name.size()>18)w.name=w.name.substr(0,17)+L"…";
    requestLook(id);   // drawn once it's built (see takeLooks in crowdTick)
    w.test=test;w.seed=nameHash(id,L"seed");
    float inset=safeLeft(),half=14*crowdScale();
    w.x=roll(inset+half,W-inset-half);
    w.y=-2;w.vy=120.f*W/1080.f;w.mode=Falling;w.dir=roll(0,1)<.5f?-1:1;
    w.active=nowMs();
    if(!text.empty()){say(w,text);w.saidAt=0;}   // shown once they land
    crowd.push_back(std::move(w));
}
std::wstring testName(){
    static const wchar_t* who[]={L"pixel_pal",L"debug_duck",L"null_ptr",L"stack_overflow",L"semicolon_sam",L"git_gud",
        L"byte_me",L"cache_money",L"async_amy",L"tabs_not_spaces",L"off_by_one",L"lambda_lou"};
    return std::wstring(who[dice()%std::size(who)])+std::to_wstring(10+dice()%90);
}
void dropTestViewer(){
    static const wchar_t* lines[]={L"hi!",L"what are we solving today?",L"that's O(n) right?",L"let's gooo",
        L"first time here \U0001F44B",L"use a hashmap",L"nice code",L"is this two pointers?",L"good luck!",L"lol the edge case"};
    std::wstring id=testName();
    dropViewer(id,id,lines[dice()%std::size(lines)],true);
}

// ---- Gifts, likes and follows ----------------------------------------------------
void giftFrom(const std::wstring& id,const std::wstring& name,int diamonds,int count,const std::wstring& gift,bool test=false){
    diamonds=std::max(1,diamonds);
    dropViewer(id,name,L"",test,false);
    Walker* w=findWalker(id);if(!w)return;
    float k=fxk(),sc=crowdScale();
    ULONGLONG now=nowMs();
    w->gifted+=diamonds;w->active=now;
    w->glowUntil=std::max(w->glowUntil,now+std::min<ULONGLONG>(30000,8000+diamonds*300ull));
    floatText(w->id,L"+ "+(count>1?std::to_wstring(count)+L"× ":L"")+gift,0xffd34d);
    float hx=w->x,hy=w->dropping?140*k:w->y-40*sc;
    if(diamonds<5){coinsBurst(hx,hy,7);sparks(hx,hy,10);}
    else if(diamonds<100){coinsBurst(hx,hy,14);coinRain(std::min(60,14+diamonds/2));startAct(*w,L"cheer",L"");}
    else if(diamonds<1000){coinsBurst(hx,hy,20);coinRain(110);confettiRain(70);cheerAll(L"cheer");}
    else{coinsBurst(hx,hy,24);coinRain(170);confettiRain(150);cheerAll(L"jump");}
}
void likesFrom(const std::wstring& id,int likes){
    int hearts=0;for(auto& b:bits)hearts+=b.kind==BHeart;
    if(Walker* w=findWalker(id)){
        if(hearts<140)heartsAt(w->x,w->y-62*crowdScale(),std::clamp(likes,1,6));
        w->active=nowMs();
    }else if(hearts<50){
        float k=fxk(),l=safeLeft();
        heartsAt(roll(l+40*k,W-l-40*k),H-camLow()-30*k,std::clamp(likes/3,1,3));
    }
}
void followFrom(const std::wstring& id,const std::wstring& name,bool test=false){
    dropViewer(id,name,L"",test,false);
    Walker* w=findWalker(id);if(!w)return;
    float k=fxk();
    confettiBurst(w->x,w->dropping?110*k:w->y-40*crowdScale(),70);
    floatText(w->id,L"followed!",0x5ef5e8);
    startAct(*w,L"cheer",L"");
}
// Test buttons and keys, so all of it can be tried while offline.
Walker* someViewer(){
    std::vector<Walker*> v;for(auto& w:crowd)if(!w.leaving&&!w.held)v.push_back(&w);
    if(v.empty()){dropTestViewer();return crowd.empty()?nullptr:&crowd.back();}
    return v[dice()%v.size()];
}
void testGift(){
    static int step=0;
    static const std::pair<const wchar_t*,int> gifts[]={{L"Rose",1},{L"Finger Heart",5},{L"Doughnut",30},{L"Hat and Mustache",99},{L"Money Gun",500},{L"Galaxy",1000}};
    auto& g=gifts[step++%std::size(gifts)];
    if(Walker* w=someViewer()){auto id=w->id,name=w->name;giftFrom(id,name,g.second,1,g.first,true);voiceHear({3,id,name,g.first,g.second,1});}
}
void testLikes(){if(Walker* w=someViewer())likesFrom(w->id,5);}
void testFollow(){auto id=testName();followFrom(id,id,true);}
void testCommand(){
    static int step=0;
    static const wchar_t* moves[]={L"dance",L"jump",L"wave",L"fight",L"flip",L"sit",L"cheer"};
    const wchar_t* move=moves[step++%std::size(moves)];
    int live=0;for(auto& w:crowd)live+=!w.leaving;
    if(!wcscmp(move,L"fight")&&live<2){dropTestViewer();if(live==0)dropTestViewer();}
    Walker* w=someViewer();
    if(!w)return;
    // Prefer someone already on the ground.
    for(auto& o:crowd)if(!o.leaving&&!o.held&&o.mode!=Falling&&!busy(o)){w=&o;if(dice()%2)break;}
    startAct(*w,move,L"");
    floatText(w->id,std::wstring(L"!")+move,0xffffff);
}

// Called from tick(): take events from the helper and keep frames coming while anyone moves.
void crowdTick(){
    for(auto& d:takeLooks()){
        if(d.style!=chosenStyle(d.id))continue;   // they chose again while this was being drawn
        for(auto& w:crowd)if(w.id==d.id&&(w.look.empty()||w.worn!=d.style)){   // the old look stays until the new one is ready
            w.look=d.px;w.cannot=d.cannot;w.worn=d.style;w.picture=nullptr;
            if(w.act==ActSit&&(w.cannot&(1u<<ASit)))w.act=ActNone;
        }
        requestsLookReady(d.id,d.px);
    }
    std::vector<LiveEvent> events;
    {std::lock_guard<std::mutex> hold(liveLock);events.swap(liveQueue);}
    bool panelNeeds=false;
    for(auto& e:events){
        if(e.kind==0){panelNeeds=true;continue;}
        std::wstring asked;   // a song request ("!request ..."): not read aloud, shown as a note in the bubble
        bool request=requestsHear(e,asked);
        // "knight" in a message makes them a knight, before it's read aloud (the voice follows the look).
        bool swapped=false;
        if(e.kind==2&&!request){loadArtManifest();swapped=choose(e.id,styleAsked(e.text));}
        if(!request)voiceHear(e);
        if(!viewersOn)continue;
        if(e.kind==2&&request){dropViewer(e.id,e.name,asked,false);continue;}
        if(e.kind==2){
            // Chatting is what drops you in. "!dance" and friends make your character move.
            std::wstring arg,cmd=commandOf(e.text,arg);
            if(cmd.empty())dropViewer(e.id,e.name,voiceShown(e.text),false);
            else{dropViewer(e.id,e.name,L"",false,false);if(Walker* w=findWalker(e.id))startAct(*w,cmd,arg);}
            if(swapped)if(Walker* w=findWalker(e.id)){
                requestLook(e.id);
                if(!w->look.empty())sparks(w->x,w->y-32*crowdScale(),18,0x5ef5e8);
            }
        }
        else if(e.kind==3)giftFrom(e.id,e.name,e.amount,e.count,e.text);
        else if(e.kind==4)likesFrom(e.id,e.amount);
        else if(e.kind==5)followFrom(e.id,e.name);
    }
    ULONGLONG now=nowMs();
    for(auto& w:crowd)if(!w.leaving&&now-w.active>(w.test?180000ull:w.gifted?1800000ull:900000ull))w.leaving=true;
    if(!viewersOn){for(auto& w:crowd)w.leaving=true;bits.clear();floaters.clear();}
    if(!crowd.empty()||!bits.empty()||!floaters.empty())dirty=true;
    size_t count=0;for(auto& w:crowd)count+=!w.leaving;
    if(count!=crowdShown){crowdShown=count;panelNeeds=true;}
    if(panelNeeds)updatePanel();
}
struct Ledge{float left,right,top;bool solid;int key=-1;};   // key: which surface (0 floor, 1 Spotify card, 100+ Be right back's platforms, 1000+ yours)
void propsLedges(std::vector<Ledge>& out);bool propsPlan(Walker& w);bool propsWalked(Walker& w);bool propsLanded(Walker& w,int key);void propsLeapStep(Walker& w,float dt);void propsPerch(Walker& w);   // props.h
std::vector<Ledge> stageLedges;   // platforms of the Be right back scene, set while it shows
const wchar_t* breakText=L"Be right back";
// A gold crown, drawn as pixel art to match the characters (11 x 7 art pixels).
com_ptr<ID2D1Bitmap> makeCrown(bool big){
    static const char* rows[]={".O...O...O.","OYO.OYO.OYO","OYYOYWYOYYO","OYYYYYYYYYO","OYYYYRYYYYO","OWYYYYYYYYO","OOOOOOOOOOO"};
    uint32_t px[7*11];
    for(int y=0;y<7;y++)for(int x=0;x<11;x++){
        char c=rows[y][x];
        px[y*11+x]=c=='O'?0xff7a4a00:c=='Y'?0xffffc83a:c=='W'?0xfffff1a8:c=='R'?(big?0xff4fd8ff:0xffe8364f):0;
    }
    com_ptr<ID2D1Bitmap> b;
    dc->CreateBitmap(D2D1::SizeU(11,7),px,11*4,D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),b.put());
    return b;
}
// Drawn after the Spotify card, straight onto the output, so viewers stand on it.
void drawCrowd(){
    static ULONGLONG last=0;
    ULONGLONG now=nowMs();
    float dt=last?std::clamp((now-last)/1000.f,0.f,.05f):0;last=now;
    if(crowd.empty()&&bits.empty()&&floaters.empty())return;
    float k=W/1080.f,sc=crowdScale(),g=2600*k,speed=34*sc,half=11*sc;
    float inset=safeLeft(),minX=inset+half+4*k,maxX=W-inset-half-4*k;
    // The floor is the camera's top edge when that's at the bottom. Whoever stands on it rides along
    // as it glides (below); anyone in the air as it comes up past them is lifted onto it.
    const float ground=float(H-camLow())-roundf(6*k);
    for(auto& w:crowd)if(!w.held&&w.y>ground)w.y=ground;
    // What they can stand on: the bottom of the frame, the Spotify card (a solid block)
    // and the Be right back scene's platforms.
    std::vector<Ledge> ledges;
    ledges.push_back({-1e6f,1e6f,ground,false,0});
    // Keep the card solid through a brief blink (a song change), so nobody falls through it.
    static D2D1_RECT_F lastBox{};static ULONGLONG boxSeen=0;
    if(musicBoxOn){lastBox=musicBox;boxSeen=now;}
    if(boxSeen&&now-boxSeen<1500)ledges.push_back({lastBox.left+8*k,lastBox.right-8*k,lastBox.top,true,1});
    // (Standby screens have no card to stand on any more: just text, so they stay on the floor.)
    if(status==breakText)for(auto& l:stageLedges)ledges.push_back(l);
    propsLedges(ledges);
    auto standingOn=[&](float x,float y)->int{
        for(int i=0;i<(int)ledges.size();i++)if(fabsf(y-ledges[i].top)<.75f&&x>=ledges[i].left&&x<=ledges[i].right)return i;
        return -1;
    };
    auto plan=[&](Walker& w){
        if(propsPlan(w))return;
        if(roll(0,1)<.58f){
            w.mode=Walking;w.timer=roll(1.4f,4.5f);w.turnAtEdge=roll(0,1)<.6f;
            w.dir=w.x<minX+60*k?1:w.x>maxX-60*k?-1:(roll(0,1)<.5f?-1:1);
        }else{w.mode=Standing;w.timer=roll(1.f,4.f);}
    };
    auto finish=[&](Walker& v){v.act=ActNone;v.phase=0;v.foe.clear();if(v.mode!=Falling){v.mode=Standing;v.timer=roll(.5f,1.5f);}};
    // Ends a fight for both sides.
    auto release=[&](Walker& w){
        if(Walker* t=findWalker(w.foe))if(t->foe==w.id&&(t->act==ActFought||t->act==ActFight))finish(*t);
        finish(w);
    };
    // One step of a command while standing on something.
    auto actStep=[&](Walker& w){
        switch(w.act){
        case ActAir:case ActFlip:finish(w);w.tilt=0;break;   // landed
        case ActDance:{
            int beat=int(w.actT/.3f),before=int(std::max(0.f,w.actT-dt)/.3f);
            if(beat!=before){w.squash=.1f;if(beat%2==0)noteAt(w.x+roll(-12,12)*sc,w.y-60*sc);}
            if(w.actT>=w.actLen)finish(w);
            break;}
        case ActFought:{
            Walker* f=findWalker(w.foe);
            if(f)w.dir=f->x<w.x?-1:1;
            if(!f||w.actT>=w.actLen)finish(w);
            break;}
        case ActFight:{
            if(w.phase==2){if(w.actT>=w.actLen)finish(w);break;}   // shadowboxing
            Walker* t=findWalker(w.foe);
            if(w.phase==3){                                       // the one who was challenged
                if(!t||t->held||t->act!=ActFight||w.actT>=w.actLen)finish(w);
                else w.dir=t->x<w.x?-1:1;
                break;
            }
            if(!t||t->held||(t->act!=ActFought&&t->act!=ActFight)){finish(w);break;}
            w.dir=t->x<w.x?-1:1;
            if(w.phase==0){
                if(t->mode==Falling)break;                        // wait for them to land
                float dx=t->x-w.x,dy=t->y-w.y;
                if(fabsf(dx)<=38*sc&&fabsf(dy)<1){
                    if(fabsf(dx)<20*sc)w.x=std::clamp(t->x-(dx>=0?1.f:-1.f)*22*sc,minX,maxX);
                    w.dir=t->x<w.x?-1:1;
                    w.phase=1;w.actT=0;w.actLen=1.6f;
                    t->act=ActFight;t->phase=3;t->actT=0;t->actLen=4;t->foe=w.id;t->dir=-w.dir;
                    break;
                }
                if(++w.tries>3){release(w);break;}
                // Leap at them along a set arc that lands right beside them, on their ledge.
                int on=standingOn(t->x,t->y);
                float side=dx>0?1.f:-1.f,gap=24*sc,lo=on>=0?ledges[on].left:minX,hi=on>=0?ledges[on].right:maxX;
                lo=std::max(lo,minX);hi=std::min(hi,maxX);
                float spot=t->x-side*gap;
                if(spot<lo||spot>hi)spot=t->x+side*gap;
                spot=std::clamp(spot,lo,hi);
                w.fromX=w.x;w.fromY=w.y;w.toX=spot;w.toY=t->y;
                w.arc=fabsf(w.fromY-w.toY)/2+46*sc;
                w.actLen=std::clamp(hypotf(w.toX-w.fromX,w.toY-w.fromY)/(900*k),.42f,.85f);
                w.phase=4;w.actT=0;w.mode=Falling;w.vx=(w.toX>=w.fromX?1.f:-1.f);w.vy=0;w.dir=w.vx<0?-1:1;
                break;
            }
            // Brawl, then one of them goes down.
            t->dir=w.x<t->x?-1:1;
            {int hit=int(w.actT/.27f),was=int(std::max(0.f,w.actT-dt)/.27f);
            if(hit!=was)sparks((w.x+t->x)/2,w.y-34*sc,5);}
            if(w.actT>=w.actLen){
                Walker& loser=w.wins?*t:w;Walker& winner=w.wins?w:*t;
                float away=loser.x<winner.x?-1.f:1.f;
                winner.act=ActCheer;winner.actT=0;winner.actLen=1.8f;winner.foe.clear();winner.phase=0;
                loser.act=ActHurt;loser.actT=0;loser.actLen=2.6f;loser.foe.clear();loser.phase=0;
                loser.vy=-sqrtf(2*g*12*sc);loser.vx=away*150*k;loser.mode=Falling;
                sparks(loser.x,loser.y-30*sc,16);
                floatText(loser.id,L"K.O.!",0xff5c6c);
            }
            break;}
        default:if(w.actT>=w.actLen)finish(w);break;
        }
    };
    for(auto& w:crowd){
        w.fade=std::clamp(w.fade+dt*(w.leaving?-1.7f:4.f),0.f,1.f);
        w.squash=std::max(0.f,w.squash-dt);
        if(w.act!=ActFlip)w.tilt+=(0-w.tilt)*std::min(1.f,dt*8);
        if(w.held){w.anim+=dt*9;w.active=now;continue;}
        if(w.act)w.actT+=dt;
        if(w.act==ActFight&&w.phase==4){
            float u=std::min(1.f,w.actT/w.actLen);
            w.x=w.fromX+(w.toX-w.fromX)*u;
            w.y=w.fromY+(w.toY-w.fromY)*u-4*u*(1-u)*w.arc;
            w.anim+=dt*14;
            if(u>=1){w.x=w.toX;w.y=w.toY;w.vx=w.vy=0;w.mode=Standing;w.phase=0;w.actT=0;w.actLen=9;w.squash=.12f;}
            continue;
        }
        if(w.act==ActLeap){propsLeapStep(w,dt);continue;}
        propsPerch(w);
        // The surface they stand on was resized or moved (Spotify size, text size, output size):
        // ride along to the same spot on it instead of dropping off.
        if(w.mode!=Falling&&!w.held&&w.onKey>=0){
            for(auto& q:ledges){
                if(q.key!=w.onKey)continue;
                if(q.top!=w.onTop||q.left!=w.onLeft||q.right!=w.onRight){
                    if(w.onKey!=0&&w.onRight>w.onLeft)
                        w.x=q.left+(w.x-w.onLeft)*(q.right-q.left)/(w.onRight-w.onLeft);
                    w.x=std::clamp(w.x,std::max(q.left,minX),std::min(q.right,maxX));
                    w.y=q.top;
                }
                break;
            }
        }
        {
            int on=w.mode!=Falling?standingOn(w.x,w.y):-1;
            if(on>=0){w.onKey=ledges[on].key;w.onLeft=ledges[on].left;w.onRight=ledges[on].right;w.onTop=ledges[on].top;}
            else w.onKey=-1;
        }
        if(w.mode!=Falling&&standingOn(w.x,w.y)<0){
            w.vx=w.mode==Walking?w.dir*speed*.8f:0;w.vy=0;w.mode=Falling;
            if(w.act&&!busy(w))w.act=ActNone;   // the ground went away mid-dance
        }
        if(w.mode!=Falling){
            // Ended up inside the card (it appeared over them): hop back on top of it.
            for(auto& q:ledges){
                if(!q.solid||w.y<=q.top+1||w.x<=q.left-half||w.x>=q.right+half)continue;
                w.vy=-sqrtf(2*g*(w.y-q.top+16*sc));
                w.vx=w.x<q.left?speed:w.x>q.right?-speed:0;w.mode=Falling;break;
            }
            if(w.mode==Falling)continue;
        }
        if(w.act&&w.mode!=Falling){actStep(w);if(w.mode!=Falling)continue;}
        if(w.mode==Walking){
            float nx=w.x+w.dir*speed*dt;
            int on=standingOn(w.x,w.y);
            if(on>0&&(nx<ledges[on].left||nx>ledges[on].right)){
                if(w.turnAtEdge){w.dir=-w.dir;nx=w.x;w.turnAtEdge=roll(0,1)<.5f;}
                else w.vx=w.dir*speed*.9f;   // stepping off: keep moving as they drop
            }
            if(nx<minX||nx>maxX){w.dir=-w.dir;nx=std::clamp(nx,minX,maxX);}
            for(auto& q:ledges){
                if(!q.solid||w.y<=q.top+1)continue;
                bool hitLeft=w.x<=q.left-half&&nx>q.left-half,hitRight=w.x>=q.right+half&&nx<q.right+half;
                if(!hitLeft&&!hitRight)continue;
                nx=w.x;
                // Climb onto it (with enough run-up to clear the edge), or turn back.
                // One try every few seconds, so nobody hops against the wall.
                if(now>=w.nextClimb&&roll(0,1)<.65f){
                    float over=18*sc,air=2*sqrtf(2*over/g),need=half+18*sc;
                    w.vy=-sqrtf(2*g*(w.y-q.top+over));
                    w.vx=w.dir*std::max(speed*1.25f,need/air*1.4f);
                    w.mode=Falling;w.squash=.1f;
                }else{w.dir=-w.dir;w.timer=std::max(w.timer,1.2f);}
                w.nextClimb=now+2500+ULONGLONG(roll(0,2000));
                break;
            }
            w.x=nx;w.anim+=dt*10;
            if(propsWalked(w))continue;
            if(w.mode==Walking&&(w.timer-=dt)<=0)plan(w);
            if(w.mode==Falling)continue;
            if(standingOn(w.x,w.y)<0){w.mode=Falling;w.vy=0;if(!w.vx)w.vx=w.dir*speed*.8f;}
        }else if(w.mode==Standing){
            if((w.timer-=dt)<=0)plan(w);
        }else{
            float vy=std::min(w.vy+g*dt,2400*k),ny=w.y+vy*dt,nx=w.x+w.vx*dt;
            if(w.act!=ActFight)w.vx*=1-std::min(1.f,.7f*dt);                // a little air drag on throws
            if(w.act==ActFlip&&w.actLen>0)w.tilt=-360.f*std::min(1.f,w.actT/w.actLen)*w.dir;
            if(nx<minX||nx>maxX){nx=std::clamp(nx,minX,maxX);w.vx=-w.vx*.45f;}   // bounce off the sides
            if(ny<56*sc&&vy<0){ny=56*sc;vy=0;}                              // and the top edge
            for(auto& q:ledges){
                if(!q.solid||ny<=q.top+1)continue;
                if(w.x<=q.left-half&&nx>q.left-half)nx=q.left-half;
                if(w.x>=q.right+half&&nx<q.right+half)nx=q.right+half;
            }
            int land=-1;
            if(vy>0)for(int i=0;i<(int)ledges.size();i++){
                auto& q=ledges[i];
                if(w.y<=q.top+.5f&&ny>=q.top&&nx>=q.left&&nx<=q.right&&(land<0||q.top<ledges[land].top))land=i;
            }
            w.anim+=dt*14;
            if(land>=0){
                if(vy>900*k)w.squash=.16f;
                w.x=nx;w.y=ledges[land].top;w.vx=w.vy=0;w.mode=Standing;w.timer=roll(.4f,1.4f);
                if(w.act==ActAir||w.act==ActFlip){w.act=ActNone;w.tilt=0;}
                if(w.dropping){w.dropping=false;if(!w.said.empty()&&!w.saidAt)w.saidAt=nowMs();}
                if(!w.act&&!w.queued.empty()){auto c=w.queued,a=w.queuedArg;w.queued.clear();w.queuedArg.clear();startAct(w,c,a);}
                propsLanded(w,ledges[land].key);
            }else{w.x=nx;w.y=ny;w.vy=vy;}
        }
    }
    crowd.erase(std::remove_if(crowd.begin(),crowd.end(),[](const Walker& w){return w.leaving&&w.fade<=0;}),crowd.end());
    // Effects move on their own clock.
    float floorY=ground;
    for(auto& b:bits){
        b.age+=dt;if(b.age<0)continue;
        switch(b.kind){
        case BHeart:case BNote:
            b.x+=(b.vx+sinf(b.age*4+b.phase)*28*k)*dt;b.y+=b.vy*dt;b.vy*=1-std::min(1.f,.35f*dt);break;
        case BCoin:
            b.vy+=1900*k*dt;b.x+=b.vx*dt;b.y+=b.vy*dt;b.rot+=b.spin*dt;
            if(b.y>floorY-b.size&&b.vy>0){b.y=floorY-b.size;b.vy*=-.38f;b.vx*=.6f;if(++b.bounces>=2)b.life=std::min(b.life,b.age+.45f);}
            break;
        case BConfetti:
            b.vy=std::min(b.vy+700*k*dt,240*k);b.vx*=1-std::min(1.f,1.7f*dt);
            b.x+=(b.vx+sinf(b.age*6+b.phase)*36*k)*dt;b.y+=b.vy*dt;b.rot+=b.spin*dt;break;
        case BSpark:
            b.vx*=1-std::min(1.f,5*dt);b.vy*=1-std::min(1.f,5*dt);b.x+=b.vx*dt;b.y+=b.vy*dt;b.rot+=b.spin*dt;break;
        }
    }
    bits.erase(std::remove_if(bits.begin(),bits.end(),[&](const Bit& b){return b.age>=b.life||b.y>H+80*k;}),bits.end());
    for(auto& f:floaters)f.age+=dt;
    floaters.erase(std::remove_if(floaters.begin(),floaters.end(),[](const Floater& f){return f.age>=f.life;}),floaters.end());
    // Text styles follow the output size and the viewer size setting.
    float tk=k*viewersText/100.f;
    if(crowdFontsFor!=tk){
        crowdFontsFor=tk;nameFont=nullptr;bubbleFont=nullptr;floatFont=nullptr;
        writing->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,15*tk,L"en-us",nameFont.put());
        writing->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,21*tk,L"en-us",bubbleFont.put());
        writing->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,24*tk,L"en-us",floatFont.put());
        if(nameFont)nameFont->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        if(bubbleFont)bubbleFont->SetWordWrapping(DWRITE_WORD_WRAPPING_EMERGENCY_BREAK);
        if(floatFont)floatFont->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }
    D2D1_MATRIX_3X2_F saved;dc->GetTransform(&saved);
    if(!crownArt[0]){crownArt[0]=makeCrown(false);crownArt[1]=makeCrown(true);}
    for(auto& w:crowd){
        w.headY=w.y-52*sc;
        if(w.look.empty())continue;
        if(!w.picture)dc->CreateBitmap(D2D1::SizeU(atlasW,atlasH),w.look.data(),atlasW*4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),w.picture.put());
        if(!w.picture)continue;
        // Pick the pose. Rows: 1 left, 2 facing the camera, 3 right.
        int an=AWalk,row=2,frame=0;float lift=0,drop=0;
        bool ground=w.mode!=Falling;
        if(w.held){frame=1+int(w.anim)%8;}
        else if(w.act==ActHurt){
            an=AHurt;row=0;float t=w.actT,up=.45f;
            frame=t<.5f?int(t/.5f*6):t>w.actLen-up?int((w.actLen-t)/up*6):5;
            frame=std::clamp(frame,0,5);
            static const float sink[]={0,2,8,12,17,20};drop=sink[frame]*sc;
        }
        else if(w.act==ActFight&&w.phase!=0&&ground){an=ASlash;row=w.dir<0?1:3;frame=int(w.actT*13)%6;}
        else if(w.act==ActFought&&ground){an=AIdle;row=w.dir<0?1:3;frame=int(w.actT*2.5f)%2;}
        else if(w.act==ActAir&&!ground){an=AEmote;frame=2;}
        else if(w.act==ActFlip&&!ground){frame=0;}
        else if(w.act==ActWave&&ground){an=ASpell;frame=int(w.actT*6)%2?5:4;}
        else if(w.act==ActCheer&&ground){bool up=int(w.actT*5)%2;an=up?ASpell:AEmote;frame=up?5:2;lift=up?-3*sc:0;}
        else if(w.act==ActSit&&ground&&w.phase==1){an=ASit;frame=2;drop=sc;}                       // on a bench
        else if(w.act==ActSit&&ground){an=ASit;frame=w.actT<.12f?0:1;drop=8*sc;if(w.phase==2)row=w.dir<0?1:3;}   // on the floor; by a campfire, facing it
        else if(w.act==ActDance&&ground){
            static const int moves[8][3]={{ASpell,2,5},{AWalk,1,2},{AEmote,2,2},{AWalk,3,6},{ASpell,2,4},{ASpell,2,2},{AEmote,2,2},{ASpell,2,5}};
            int beat=int(w.actT/.3f)%8;an=moves[beat][0];row=moves[beat][1];frame=moves[beat][2];
            lift=-fabsf(sinf(w.actT*3.14159f/.3f))*6*sc;
        }
        else if(w.mode==Walking){row=w.dir<0?1:3;frame=1+int(w.anim)%8;}
        else if(w.mode==Falling){
            if(w.vx!=0){row=w.vx<0?1:3;frame=4;}
            else frame=w.dropping?1+int(w.anim)%8:0;
        }else{an=AIdle;frame=int((now+w.seed%1000)/650)%2;}   // standing: breathing
        if(now<w.talkUntil&&!w.held&&ground)lift-=fabsf(sinf(now/85.f))*3*sc;   // talking
        if(an==AEmote&&(w.cannot&(1u<<AEmote))){an=ASpell;frame=5;}   // no "ta-da" art for this outfit: arms up instead
        if(an==AIdle&&(w.cannot&(1u<<AIdle))){an=AWalk;frame=0;}
        const AnimRect& r=animRects[an];
        float size=cell*sc,left=roundf(w.x-size/2),top=roundf(w.y-62*sc+lift);
        w.headY=w.y-52*sc+lift+drop;
        float s=w.squash>0?w.squash/.16f:0;
        float a=w.fade;
        // A gold glow after a gift.
        if(now<w.glowUntil){
            float ga=std::min(1.f,(w.glowUntil-now)/1500.f)*a*(.85f+.15f*sinf(now/180.f));
            for(int i=0;i<6;i++){
                ink->SetColor(D2D1::ColorF(0xffd34d,.055f*ga));
                dc->FillEllipse(D2D1::Ellipse({w.x,w.y-27*sc+drop*.5f},(16+i*4.5f)*sc,(27+i*4.5f)*sc),ink.get());
            }
            if(roll(0,1)<dt*6){Bit b{BSpark,w.x+roll(-18,18)*sc,w.y-roll(4,56)*sc,0,-roll(10,40)*k,roll(.4f,.7f),roll(5,9)*k,0xffe27a};addBit(b);}
        }
        dc->SetTransform(D2D1::Matrix3x2F::Scale(1+.12f*s,1-.16f*s,{w.x,w.y})*D2D1::Matrix3x2F::Rotation(w.tilt,{w.x,w.y-30*sc})*saved);
        dc->DrawBitmap(w.picture.get(),D2D1::RectF(left,top,left+size,top+size),a,D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR,
            D2D1::RectF(float(r.x+frame*cell),float(r.y+row*cell),float(r.x+frame*cell+cell),float(r.y+row*cell+cell)));
        // Supporters wear a crown (blue gem from 100 diamonds).
        if(w.gifted>=5&&crownArt[w.gifted>=100]){
            float cw=11*sc,ch=7*sc,cx=roundf(w.x-cw/2),cy=roundf(w.headY-5*sc);
            dc->DrawBitmap(crownArt[w.gifted>=100].get(),D2D1::RectF(cx,cy,cx+cw,cy+ch),a,D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
            w.headY-=5*sc;
        }
        dc->SetTransform(saved);
    }
    // Effects in front of the characters.
    if(!heartShape){
        com_ptr<ID2D1Factory> own;dc->GetFactory(own.put());   // geometry must come from the drawing context's factory
        com_ptr<ID2D1GeometrySink> sink;
        if(own&&SUCCEEDED(own->CreatePathGeometry(heartShape.put()))&&SUCCEEDED(heartShape->Open(sink.put()))){
            sink->BeginFigure({0,.42f},D2D1_FIGURE_BEGIN_FILLED);
            sink->AddBezier(D2D1::BezierSegment({-.62f,.02f},{-.56f,-.64f},{0,-.22f}));
            sink->AddBezier(D2D1::BezierSegment({.56f,-.64f},{.62f,.02f},{0,.42f}));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);sink->Close();
        }else heartShape=nullptr;
    }
    for(auto& b:bits){
        if(b.age<0)continue;
        float fadeOut=b.kind==BCoin?.45f:b.life*.35f;
        float a=std::min(1.f,b.age/.12f)*std::clamp((b.life-b.age)/fadeOut,0.f,1.f);
        switch(b.kind){
        case BHeart:
            if(!heartShape)break;
            ink->SetColor(D2D1::ColorF(b.color,.92f*a));
            dc->SetTransform(D2D1::Matrix3x2F::Scale(b.size,b.size)*D2D1::Matrix3x2F::Rotation(sinf(b.age*3+b.phase)*12)*D2D1::Matrix3x2F::Translation(b.x,b.y)*saved);
            dc->FillGeometry(heartShape.get(),ink.get());
            dc->SetTransform(saved);
            break;
        case BNote:{
            float z=b.size;
            ink->SetColor(D2D1::ColorF(b.color,.9f*a));
            dc->FillEllipse(D2D1::Ellipse({b.x-.22f*z,b.y+.32f*z},.3f*z,.22f*z),ink.get());
            dc->FillRectangle(D2D1::RectF(b.x,b.y-.5f*z,b.x+.11f*z,b.y+.32f*z),ink.get());
            dc->FillRectangle(D2D1::RectF(b.x,b.y-.5f*z,b.x+.36f*z,b.y-.36f*z),ink.get());
            break;}
        case BCoin:{
            float rx=std::max(1.5f*k,b.size*fabsf(cosf(b.rot)));
            ink->SetColor(D2D1::ColorF(0xb87a10,a));dc->FillEllipse(D2D1::Ellipse({b.x,b.y},rx,b.size),ink.get());
            ink->SetColor(D2D1::ColorF(0xf7b82c,a));dc->FillEllipse(D2D1::Ellipse({b.x,b.y},rx*.84f,b.size*.84f),ink.get());
            ink->SetColor(D2D1::ColorF(0xffe27a,a));dc->FillEllipse(D2D1::Ellipse({b.x-rx*.12f,b.y-b.size*.12f},rx*.45f,b.size*.45f),ink.get());
            break;}
        case BConfetti:{
            float wdt=b.size*(.35f+.65f*fabsf(cosf(b.age*5+b.phase)));
            ink->SetColor(D2D1::ColorF(b.color,a));
            dc->SetTransform(D2D1::Matrix3x2F::Rotation(b.rot,{b.x,b.y})*saved);
            dc->FillRectangle(D2D1::RectF(b.x-wdt/2,b.y-b.size*.22f,b.x+wdt/2,b.y+b.size*.22f),ink.get());
            dc->SetTransform(saved);
            break;}
        case BSpark:{
            float z=b.size*(1-b.age/b.life*.6f);
            ink->SetColor(D2D1::ColorF(b.color,a));
            dc->SetTransform(D2D1::Matrix3x2F::Rotation(b.rot,{b.x,b.y})*saved);
            dc->FillRectangle(D2D1::RectF(b.x-z,b.y-z*.17f,b.x+z,b.y+z*.17f),ink.get());
            dc->FillRectangle(D2D1::RectF(b.x-z*.17f,b.y-z,b.x+z*.17f,b.y+z),ink.get());
            dc->SetTransform(saved);
            break;}
        }
    }
    if(!nameFont||!bubbleFont)return;
    auto measure=[&](const std::wstring& t,IDWriteTextFormat* f,float maxW,com_ptr<IDWriteTextLayout>& layout)->DWRITE_TEXT_METRICS{
        DWRITE_TEXT_METRICS m{};
        if(SUCCEEDED(writing->CreateTextLayout(t.c_str(),(UINT32)t.size(),f,maxW,1000,layout.put())))layout->GetMetrics(&m);
        return m;
    };
    // Name tags (nudged up when two would overlap), then speech bubbles on top.
    std::vector<D2D1_RECT_F> placed,bubbles;
    std::vector<Walker*> order;for(auto& w:crowd)order.push_back(&w);
    for(int pass=0;pass<2;pass++){
    if(pass==1)std::stable_sort(order.begin(),order.end(),[](Walker* a,Walker* b){return a->saidAt<b->saidAt;});
    for(Walker* wp:order){auto& w=*wp;
        float headTop=w.headY-1*sc,alpha=w.fade;
        if(pass==0){
            com_ptr<IDWriteTextLayout> layout;auto m=measure(w.name,nameFont.get(),600*k,layout);
            w.tagTop=headTop;
            if(!layout)continue;
            float pw=m.width+14*tk,ph=m.height+3*tk,px=roundf(w.x-pw/2),py=roundf(headTop-ph-3*k);
            for(int tries=0;tries<6;tries++){
                bool clash=false;
                for(auto& r:placed)if(px<r.right+2*k&&px+pw>r.left-2*k&&py<r.bottom+2*k&&py+ph>r.top-2*k){py=r.top-ph-3*k;clash=true;}
                if(!clash)break;
            }
            placed.push_back({px,py,px+pw,py+ph});w.tagTop=py;
            bool gold=w.gifted>=5;
            ink->SetColor(gold?D2D1::ColorF(0x3a2a06,.72f*alpha):D2D1::ColorF(0x0d0f13,.58f*alpha));
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(px,py,px+pw,py+ph),ph/2,ph/2),ink.get());
            ink->SetColor(gold?D2D1::ColorF(0xffd34d,.98f*alpha):D2D1::ColorF(0xffffff,.95f*alpha));
            dc->DrawTextLayout({px+7*tk,py+1.5f*tk},layout.get(),ink.get(),D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
            continue;
        }
        if(w.said.empty()||!w.saidAt)continue;
        ULONGLONG age=now-w.saidAt;
        if(age>=w.saidFor){w.said.clear();continue;}
        float a=alpha*std::min(1.f,std::min(age/180.f,(w.saidFor-age)/400.f));
        com_ptr<IDWriteTextLayout> layout;auto m=measure(w.said,bubbleFont.get(),300*tk,layout);
        if(!layout)continue;
        float pad=11*tk,bw=m.width+2*pad,bh=m.height+2*pad*.8f,tail=9*tk;
        float bottom=w.tagTop-5*tk-tail,bx=std::clamp(w.x-bw/2,inset+6*k,W-inset-6*k-bw),by=std::max(6*k,bottom-bh);
        // Keep bubbles from covering each other: lift a bubble above any it would overlap.
        for(int tries=0;tries<8;tries++){
            bool clash=false;
            for(auto& r:bubbles)if(bx<r.right+3*k&&bx+bw>r.left-3*k&&by<r.bottom+3*k&&by+bh>r.top-3*k){by=r.top-bh-6*k;clash=true;}
            if(!clash)break;
        }
        by=std::max(6*k,by);
        bubbles.push_back({bx,by,bx+bw,by+bh});
        bx=roundf(bx);by=roundf(by);
        com_ptr<ID2D1PathGeometry> shape;com_ptr<ID2D1GeometrySink> sink;
        // A soft dark rim keeps white bubbles readable over white page content.
        ink->SetColor(D2D1::ColorF(0x000000,.35f*a));
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx-1.5f*k,by-1.5f*k,bx+bw+1.5f*k,by+bh+2.5f*k),14.5f*tk,14.5f*tk),ink.get());
        ink->SetColor(D2D1::ColorF(0xffffff,.96f*a));
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx,by,bx+bw,by+bh),13*tk,13*tk),ink.get());
        float tx=std::clamp(w.x,bx+16*tk,bx+bw-16*tk);
        com_ptr<ID2D1Factory> own;dc->GetFactory(own.put());   // geometry must come from the drawing context's factory
        if(own&&SUCCEEDED(own->CreatePathGeometry(shape.put()))&&SUCCEEDED(shape->Open(sink.put()))){
            sink->BeginFigure({tx-8*tk,by+bh-1},D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLine({tx+8*tk,by+bh-1});sink->AddLine({w.x,std::max(by+bh+tail,w.tagTop-3*k)});   // points at the speaker, even when lifted
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);sink->Close();
            dc->FillGeometry(shape.get(),ink.get());
        }
        ink->SetColor(D2D1::ColorF(0x16181d,a));
        dc->DrawTextLayout({bx+pad,by+pad*.8f},layout.get(),ink.get(),D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    }}
    // Floating labels ("+ Rose", "followed!", "K.O.!") rise from the viewer they belong to.
    if(floatFont){
        std::map<std::wstring,int> stack;
        for(auto it=floaters.rbegin();it!=floaters.rend();++it){
            auto& f=*it;
            Walker* w=findWalker(f.id);
            float bx=w?w->x:f.x,by=w?w->tagTop-6*k:f.y;
            if(w){f.x=bx;f.y=by;}
            int n=stack[f.id]++;
            float a=std::min(1.f,f.age/.15f)*std::clamp((f.life-f.age)/.5f,0.f,1.f);
            com_ptr<IDWriteTextLayout> layout;auto m=measure(f.text,floatFont.get(),900*k,layout);
            if(!layout)continue;
            float x=std::clamp(bx-m.width/2,inset+6*k,W-inset-6*k-m.width),y=by-m.height-f.age*40*k-n*m.height;
            ink->SetColor(D2D1::ColorF(0x000000,.6f*a));
            dc->DrawTextLayout({x+2*k,y+2*k},layout.get(),ink.get(),D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
            ink->SetColor(D2D1::ColorF(f.color,a));
            dc->DrawTextLayout({x,y},layout.get(),ink.get(),D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        }
    }
}

// ---- Dragging viewers with the mouse (viewer window or panel preview) ----------
// Coordinates are output pixels. Grab picks the character drawn on top.
int heldViewer=-1;
bool grabViewer(float x,float y){
    float sc=crowdScale();
    for(int i=(int)crowd.size()-1;i>=0;i--){
        auto& w=crowd[i];
        if(w.leaving||w.look.empty())continue;
        if(fabsf(x-w.x)<=15*sc&&y<=w.y+2*sc&&y>=w.y-56*sc){
            heldViewer=i;w.held=true;w.mode=Falling;w.vx=w.vy=0;w.act=ActNone;w.tilt=0;w.queued.clear();
            w.grabX=w.x-x;w.grabY=w.y-y;w.throwX=w.throwY=0;w.movedAt=nowMs();
            if(w.dropping){w.dropping=false;if(!w.said.empty()&&!w.saidAt)w.saidAt=nowMs();}
            dirty=true;return true;
        }
    }
    return false;
}
bool overViewer(float x,float y){
    float sc=crowdScale();
    for(auto& w:crowd)if(!w.leaving&&fabsf(x-w.x)<=15*sc&&y<=w.y+2*sc&&y>=w.y-56*sc)return true;
    return false;
}
void dragViewer(float x,float y){
    if(heldViewer<0||heldViewer>=(int)crowd.size())return;
    auto& w=crowd[heldViewer];
    float sc=crowdScale(),inset=phoneSafe?roundf(W*phoneInset):0,half=11*sc;
    float nx=std::clamp(x+w.grabX,inset+half,W-inset-half),ny=std::clamp(y+w.grabY,56*sc,float(H-camLow()));
    ULONGLONG now=nowMs();
    float dt=std::max(.008f,(now-w.movedAt)/1000.f);w.movedAt=now;
    // Smoothed hand speed, used for the throw on release.
    w.throwX=w.throwX*.5f+(nx-w.x)/dt*.5f;w.throwY=w.throwY*.5f+(ny-w.y)/dt*.5f;
    w.tilt=std::clamp(-(nx-w.x)/dt/40.f,-22.f,22.f);
    w.x=nx;w.y=ny;dirty=true;
}
void releaseViewer(){
    if(heldViewer<0||heldViewer>=(int)crowd.size()){heldViewer=-1;return;}
    auto& w=crowd[heldViewer];heldViewer=-1;
    float k=W/1080.f,cap=2600*k;
    bool fresh=nowMs()-w.movedAt<90;   // still moving when let go = a throw
    w.held=false;w.mode=Falling;
    w.vx=fresh?std::clamp(w.throwX,-cap,cap):0;w.vy=fresh?std::clamp(w.throwY,-cap,cap):0;
    w.dir=w.vx<0?-1:1;dirty=true;
}
// A new streamer: every character from the last LIVE leaves (a quick fade), with what they
// were saying, and the hearts, coins, confetti and floating text still in the air.
void crowdForget(){
    if(heldViewer>=0)releaseViewer();
    for(auto& w:crowd){w.leaving=true;w.held=false;w.said.clear();w.saidFor=0;w.queued.clear();w.talkUntil=0;}
    bits.clear();floaters.clear();dirty=true;
}

// ---- Be right back scene ------------------------------------------------------------
// The last stream frame, blurred, behind a title card that viewers can stand on, plus two
// floating platforms. Shown while paused (Pause button or Ctrl+Alt+P).
ULONGLONG breakSince=0;
com_ptr<ID2D1Effect> breakShrink,breakSoften;
com_ptr<IDWriteTextFormat> breakTitle,breakLine,breakSmall;float breakFontsFor=0;int breakFontsW=0;
void drawBreak(){
    // Dark and quiet: flat near-black, light type, hairline platforms.
    float k=W/1080.f,inset=safeLeft(),t=k*streamText/100.f;   // t: text and its spacing
    ink->SetColor(D2D1::ColorF(0x0d0d0d));
    dc->FillRectangle(D2D1::RectF(0,0,float(W),float(H)),ink.get());
    const wchar_t* commands=L"chat to join   ·   !jump  !dance  !wave  !sit  !flip  !fight";
    if(breakFontsFor!=t||breakFontsW!=W){
        breakFontsFor=t;breakFontsW=W;breakTitle=breakLine=breakSmall=nullptr;
        // Large sizes shrink just enough to stay inside the phone-safe width.
        auto fitted=[&](com_ptr<IDWriteTextFormat>& f,DWRITE_FONT_WEIGHT weight,float size,const wchar_t* longest){
            for(int pass=0;pass<2;pass++){
                f=nullptr;
                if(FAILED(writing->CreateTextFormat(L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",f.put())))return;
                com_ptr<IDWriteTextLayout> m;float room=(W-2*inset)*.94f;
                if(pass||FAILED(writing->CreateTextLayout(longest,(UINT32)wcslen(longest),f.get(),20000,size*2,m.put())))return;
                DWRITE_TEXT_METRICS tm{};m->GetMetrics(&tm);
                if(tm.width<=room)return;
                size*=room/tm.width;
            }
        };
        fitted(breakTitle,DWRITE_FONT_WEIGHT_SEMI_LIGHT,82*t,L"Be right back");
        fitted(breakLine,DWRITE_FONT_WEIGHT_NORMAL,30*t,L"away  00:00");
        fitted(breakSmall,DWRITE_FONT_WEIGHT_NORMAL,25*t,commands);
        for(auto* f:{breakTitle.get(),breakLine.get(),breakSmall.get()})if(f){f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);}
    }
    auto text=[&](const std::wstring& t,IDWriteTextFormat* f,float y,float h,uint32_t color,float alpha=1){
        if(!f)return;
        ink->SetColor(D2D1::ColorF(color,alpha));
        dc->DrawText(t.c_str(),(UINT32)t.size(),f,D2D1::RectF(inset,y,W-inset,y+h),ink.get(),D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    };
    bool invite=viewersOn;
    float mid=roundf(H*.42f),titleTop=mid-56*t;
    ULONGLONG away=breakSince?(nowMs()-breakSince)/1000:0;
    wchar_t clock[32];swprintf(clock,32,L"away  %llu:%02llu",away/60,away%60);
    text(L"Be right back",breakTitle.get(),titleTop,112*t,0xededed);
    text(clock,breakLine.get(),titleTop+118*t,44*t,0x6e6e6e);
    // A small mint dot before the clock: still connected.
    {
        com_ptr<IDWriteTextLayout> m;float wide=0;
        if(breakLine&&SUCCEEDED(writing->CreateTextLayout(clock,(UINT32)wcslen(clock),breakLine.get(),2000,100,m.put()))){DWRITE_TEXT_METRICS tm{};m->GetMetrics(&tm);wide=tm.width;}
        ink->SetColor(D2D1::ColorF(0x86d9c6,.8f));
        dc->FillEllipse(D2D1::Ellipse({W/2.f-wide/2-17*t,titleTop+141*t},5*t,5*t),ink.get());
    }
    if(invite)text(commands,breakSmall.get(),titleTop+196*t,40*t,0x4d4d4d);
    // Where the viewers stand: chunky brick platforms, one above the title and two below.
    stageLedges.clear();
    auto bricks=[&](float x0,float x1,float top){
        float bw=roundf(40*k),bh=roundf(15*k),gap=std::max(2.f,roundf(3*k)),lip=std::max(2.f,roundf(4*k));
        int count=std::max(2,int(roundf((x1-x0)/bw)));
        x0=roundf((x0+x1)/2-count*bw/2);x1=x0+count*bw;top=roundf(top);
        float bottom=top+lip+2*bh+gap;
        // Soft shadow, then mortar, then the bricks.
        ink->SetColor(D2D1::ColorF(0x000000,.35f));
        dc->FillRectangle(D2D1::RectF(x0+3*k,top+6*k,x1+3*k,bottom+8*k),ink.get());
        ink->SetColor(D2D1::ColorF(0x121212));
        dc->FillRectangle(D2D1::RectF(x0,top,x1,bottom),ink.get());
        int n=0;
        for(int row=0;row<2;row++){
            float y=top+lip+row*(bh+gap*.5f)+(row?gap*.5f:0);
            float start=x0-(row%2?bw/2:0);
            for(float x=start;x<x1;x+=bw,n++){
                float l=std::max(x0,x)+(x>x0?gap/2:0),r=std::min(x1,x+bw)-(x+bw<x1?gap/2:0);
                if(r-l<2)continue;
                uint32_t h=(uint32_t)(n*2654435761u+uint32_t(top)*40503u);
                int shade=0x2b+int((h>>13)%9)-4;                 // a little variety per brick
                uint32_t c=(shade<<16)|(shade<<8)|shade;
                ink->SetColor(D2D1::ColorF(c));
                dc->FillRectangle(D2D1::RectF(l,y,r,y+bh),ink.get());
                ink->SetColor(D2D1::ColorF(0xffffff,.05f));     // top edge catches the light
                dc->FillRectangle(D2D1::RectF(l,y,r,y+std::max(1.f,roundf(2*k))),ink.get());
                ink->SetColor(D2D1::ColorF(0x000000,.25f));     // bottom edge in shade
                dc->FillRectangle(D2D1::RectF(l,y+bh-std::max(1.f,roundf(2*k)),r,y+bh),ink.get());
            }
        }
        // The walking surface: a lighter stone lip along the top.
        ink->SetColor(D2D1::ColorF(0x464646));
        dc->FillRectangle(D2D1::RectF(x0,top,x1,top+lip),ink.get());
        ink->SetColor(D2D1::ColorF(0xffffff,.10f));
        dc->FillRectangle(D2D1::RectF(x0,top,x1,top+std::max(1.f,roundf(k))),ink.get());
        stageLedges.push_back({x0+6*k,x1-6*k,top,false,100+int(stageLedges.size())});
    };
    float span=std::min(520*t,(W-2*inset)*.8f);
    bricks(W/2.f-span/2,W/2.f+span/2,titleTop-58*k);
    if(invite){
        float pw=std::min(280*k,(W-2*inset)*.34f);
        bricks(inset+56*k,inset+56*k+pw,roundf(H*.66f));
        bricks(W-inset-56*k-pw,W-inset-56*k,roundf(H*.76f));
    }
}
