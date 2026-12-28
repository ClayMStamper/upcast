// ---- Text to speech ------------------------------------------------------------
// Chat read aloud in each viewer's own voice. live\tts.mjs (Node) makes the audio:
// free Kokoro voices on the CPU, or ElevenLabs when a key is set. This file decides
// what gets read (commands, gifts, filters, cooldowns), keeps a short queue, plays
// one line at a time, and makes the speaker's character talk.
#include <deque>
#include <wincrypt.h>
#include <mmsystem.h>
#pragma comment(lib,"winmm.lib")
#pragma comment(lib,"crypt32.lib")
void changed();
void updatePanel();

constexpr int voiceMaxChars=150;
NodeHelper voiceHelper{L"tts.mjs"};                  // live\tts.mjs (helper.h)
std::wstring voiceState=L"off",voiceDetail;
// The free local voices (Kokoro, about 450 MB) load only while they're needed: the engine reads
// chat locally (Local, or Gifts only for everything but gifts), or ElevenLabs can't be used.
std::wstring localState=L"off",localDetail;int localSent=-1;
std::wstring localFilesProblem;   // set when the helper's startup check finds the local voices couldn't load
std::wstring elevenState=L"none";long long elevenUsed=0,elevenLimit=0;
int elevenVoiceCount=-1,elevenAdded=0;bool elevenRefreshing=false;   // voices on the ElevenLabs account
std::wstring voiceKey;                                // ElevenLabs key, in memory only
struct VoiceLine{std::wstring viewer,name,text,style;bool gift=false;ULONGLONG sentAt=0;};
std::deque<VoiceLine> voiceWaiting;                   // read, not yet sent to the helper
std::map<std::wstring,VoiceLine> voiceSent;           // request id -> line
struct VoiceClip{std::wstring viewer,path,text;int ms;};
std::deque<VoiceClip> voiceReady;
std::wstring voicePlayingPath,voicePlayingViewer;ULONGLONG voicePlayingUntil=0;
std::map<std::wstring,ULONGLONG> voiceLastFrom;      // per-viewer cooldown
int voiceCounter=0;
std::vector<std::pair<std::wstring,bool>> voiceBlocked;   // word, match inside words too

void voiceLog(const std::wstring& what);
// ---- Key storage: encrypted for this Windows user (DPAPI), hex in the ini.
std::wstring protectKey(const std::wstring& key){
    if(key.empty())return L"";
    DATA_BLOB in{DWORD(key.size()*sizeof(wchar_t)),(BYTE*)key.data()},out{};
    if(!CryptProtectData(&in,L"ElevenLabs",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return L"";
    std::wstring hex;wchar_t b[3];
    for(DWORD i=0;i<out.cbData;i++){swprintf(b,3,L"%02x",out.pbData[i]);hex+=b;}
    LocalFree(out.pbData);return hex;
}
std::wstring unprotectKey(const std::wstring& hex){
    if(hex.size()<2)return L"";
    std::vector<BYTE> raw;for(size_t i=0;i+1<hex.size();i+=2)raw.push_back((BYTE)wcstoul(hex.substr(i,2).c_str(),nullptr,16));
    DATA_BLOB in{DWORD(raw.size()),raw.data()},out{};
    if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return L"";
    std::wstring key((wchar_t*)out.pbData,out.cbData/sizeof(wchar_t));
    SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);return key;
}

// ---- Helper process -------------------------------------------------------------
// The voices are optional in setup: their helper is only there when they were installed.
bool voicesInstalled(){
    static int known=-1;
    if(known<0)known=GetFileAttributesW((exeFolder()+L"\\live\\tts.mjs").c_str())!=INVALID_FILE_ATTRIBUTES;
    return known==1;
}
void voiceSend(const std::wstring& line){voiceHelper.send(line);}
void voiceStatus(const std::wstring& s,const std::wstring& d){voiceHelper.post({L"status",s,d});}
// Runs the helper while voices are on.
void restartVoice(){
    voiceHelper.want=voiceOn;voiceHelper.restart();
    if(!voiceOn)voiceStatus(L"off",L"");
}
// Volume up to 100% is Upcast's own output level, so a change is heard at once, even in the
// middle of a line. Above 100% the lines themselves are made louder (from the next line on).
void applyVoiceVolume(){
    DWORD v=DWORD(0xFFFF*std::min(voiceVolume,100)/100);
    waveOutSetVolume(nullptr,v|(v<<16));
}
void startVoiceWatcher(){
    if(keyUnread&&output){voiceLog(L"saved ElevenLabs key not readable yet, retrying");SetTimer(output,11,3000,nullptr);}
    applyVoiceVolume();
    voiceHelper.start();
    restartVoice();
}

// ---- What gets read ---------------------------------------------------------------
std::wstring voiceFolder(){
    wchar_t p[MAX_PATH]{};GetEnvironmentVariableW(L"LOCALAPPDATA",p,MAX_PATH);
    return std::wstring(p)+L"\\Upcast";
}
// The blocked-words list lives next to the settings, so it survives updates and can be edited.
void loadVoiceBlocked(){
    std::wstring file=voiceFolder()+L"\\voice-blocked.txt";
    if(GetFileAttributesW(file.c_str())==INVALID_FILE_ATTRIBUTES){
        // Defaults are stored ROT13 here so the source isn't a list of slurs; the file is plain.
        static const char* rot[]={"*avtt","*snttbg","*ergneq","*genaal","pubax","fcvp","xvxr","pbba","jrgonpx","tbbx","qlxr","sn","xlf","*xvyy lbhefrys","encr","*encvfg","uvgyre","anmv","*crqb"};
        std::string text="# Messages containing any of these are never read aloud (one per line).\r\n"
                         "# A leading * also matches inside longer words. Lines starting with # are ignored.\r\n";
        for(auto r:rot){std::string w=r;for(auto& c:w)if(isalpha((unsigned char)c))c=char((c-'a'+13)%26+'a');text+=w+"\r\n";}
        CreateDirectoryW(voiceFolder().c_str(),nullptr);
        if(FILE* f=_wfopen(file.c_str(),L"wb")){fwrite(text.data(),1,text.size(),f);fclose(f);}
    }
    voiceBlocked.clear();
    if(FILE* f=_wfopen(file.c_str(),L"rb")){
        std::string all;char b[4096];size_t n;while((n=fread(b,1,sizeof(b),f))>0)all.append(b,n);fclose(f);
        size_t a=0;
        while(a<all.size()){
            size_t e=all.find('\n',a);if(e==std::string::npos)e=all.size();
            std::wstring w=lower(fromUtf8(all.substr(a,e-a)));a=e+1;
            while(!w.empty()&&iswspace(w.back()))w.pop_back();
            while(!w.empty()&&iswspace(w.front()))w.erase(0,1);
            if(w.empty()||w[0]==L'#')continue;
            bool inside=w[0]==L'*';if(inside)w.erase(0,1);
            if(!w.empty())voiceBlocked.push_back({w,inside});
        }
    }
}
// Letters only, with common look-alike swaps (1->i, 0->o, $->s...).
std::wstring squash(const std::wstring& s){
    std::wstring o;
    for(wchar_t c:s){
        c=towlower(c);
        switch(c){case L'0':c=L'o';break;case L'1':case L'!':case L'|':c=L'i';break;case L'3':c=L'e';break;case L'4':case L'@':c=L'a';break;case L'5':case L'$':c=L's';break;case L'7':c=L't';break;}
        if(iswalpha(c))o+=c;else if(iswspace(c)&&!o.empty()&&o.back()!=L' ')o+=L' ';
    }
    return o;
}
bool voiceAllowed(const std::wstring& text){
    std::wstring s=L" "+squash(text)+L" ",joined;
    for(wchar_t c:s)if(c!=L' ')joined+=c;
    for(auto& [w,inside]:voiceBlocked){
        if(inside){std::wstring ww;for(wchar_t c:w)if(c!=L' ')ww+=c;if(joined.find(ww)!=std::wstring::npos)return false;}
        else if(s.find(L" "+w+L" ")!=std::wstring::npos)return false;
    }
    return true;
}
std::wstring voiceClean(std::wstring t){
    // [tags] are delivery directions for ElevenLabs ("[chuckles]", "[amused]"): short and letters
    // only, at most 3 a message. Anything else in brackets is read as plain words. The free voices skip tags.
    {
        std::wstring out;int tags=0;
        for(size_t i=0;i<t.size();){
            size_t close=t[i]==L'['?t.find(L']',i):std::wstring::npos;
            if(close==std::wstring::npos||close-i>40){out+=t[i]==L'['||t[i]==L']'?L' ':t[i];i++;continue;}
            std::wstring inner=lower(t.substr(i+1,close-i-1));
            while(!inner.empty()&&iswspace(inner.back()))inner.pop_back();
            while(!inner.empty()&&iswspace(inner[0]))inner.erase(0,1);
            bool ok=!inner.empty()&&inner.size()<=24&&tags<3&&
                std::all_of(inner.begin(),inner.end(),[](wchar_t c){return iswalpha(c)||c==L' '||c==L'-'||c==L'\'';});
            if(ok){out+=L" ["+inner+L"] ";tags++;}else out+=L" "+t.substr(i+1,close-i-1)+L" ";   // not a tag: just words
            i=close+1;
        }
        t=out;
    }
    std::wstring out,word;
    auto flush=[&]{
        std::wstring l=lower(word);
        bool link=l.find(L"http")!=std::wstring::npos||l.find(L"www.")!=std::wstring::npos||
                  (l.find(L'.')!=std::wstring::npos&&l.find(L'.')+2<l.size()&&iswalpha(l.back()));
        if(!link&&!word.empty()){if(!out.empty())out+=L' ';out+=word[0]==L'@'?word.substr(1):word;}
        word.clear();
    };
    int run=0;wchar_t last=0;
    for(wchar_t c:t){
        if(c<32)continue;
        run=c==last?run+1:1;last=c;
        if(run>3)continue;                 // "noooooo" -> "nooo"
        if(iswspace(c))flush();else word+=c;
    }
    flush();
    if(out.size()>voiceMaxChars){out=out.substr(0,voiceMaxChars);auto sp=out.find_last_of(L' ');if(sp>voiceMaxChars/2)out=out.substr(0,sp);}
    return out;
}
// "!tts hello" -> style and the words to say. Empty when it's not a voice command.
// Emotions, written in brackets: ".[scared] hi". ElevenLabs acts them out; the free voices
// only change speed and pitch. Brackets, so ".happy birthday" is still just chat.
std::wstring voiceMood(std::wstring m){
    m=lower(m);
    while(!m.empty()&&iswspace(m.back()))m.pop_back();
    while(!m.empty()&&iswspace(m[0]))m.erase(0,1);
    static const std::pair<const wchar_t*,const wchar_t*> moods[]={
        {L"scared",L"scared"},{L"afraid",L"scared"},{L"nervous",L"nervous"},{L"excited",L"excited"},{L"hype",L"excited"},
        {L"happy",L"happy"},{L"sad",L"sad"},{L"cry",L"crying"},{L"crying",L"crying"},{L"angry",L"angry"},{L"mad",L"angry"},
        {L"laugh",L"laughing"},{L"laughing",L"laughing"},{L"laughs",L"laughing"},{L"sarcastic",L"sarcastic"},{L"evil",L"evil"},
        {L"shy",L"shy"},{L"sleepy",L"sleepy"},{L"tired",L"sleepy"},{L"confused",L"confused"},{L"shocked",L"surprised"},
        {L"surprised",L"surprised"},{L"dramatic",L"dramatic"},{L"robot",L"robot"},
        {L"whisper",L"whisper"},{L"whispers",L"whisper"},{L"yell",L"yell"},{L"shout",L"yell"},{L"shouting",L"yell"},
        {L"scream",L"yell"},{L"sing",L"sing"},{L"singing",L"sing"}};
    for(auto& p:moods)if(m==p.first)return p.second;
    return L"";
}
std::wstring voiceCommand(const std::wstring& text,std::wstring& rest){
    std::wstring t=text;
    while(!t.empty()&&iswspace(t[0]))t.erase(0,1);
    if(t.size()>1&&t[0]==L'！')t[0]=L'!';
    if(t.size()>1&&(t[0]==L'。'||t[0]==L'．'))t[0]=L'.';
    // ".message" reads the message. One dot only: "..." and "...lol" are just chat.
    if(t.size()>1&&t[0]==L'.'&&t[1]!=L'.'){
        std::wstring after=t.substr(1);
        while(!after.empty()&&iswspace(after[0]))after.erase(0,1);
        if(std::none_of(after.begin(),after.end(),[](wchar_t c){return iswalnum(c)!=0;}))return L"";
        if(after[0]==L'['){                                                 // .[scared] hi
            size_t close=after.find(L']');
            if(close!=std::wstring::npos&&close<40){
                std::wstring mood=voiceMood(after.substr(1,close-1));
                rest=mood.empty()?after:after.substr(close+1);           // an unknown tag goes to ElevenLabs as is
                while(!rest.empty()&&iswspace(rest[0]))rest.erase(0,1);
                if(std::none_of(rest.begin(),rest.end(),[](wchar_t c){return iswalnum(c)!=0;}))return L"";
                return mood.empty()?L"normal":mood;
            }
        }
        std::wstring styleRest,style=voiceCommand(L"!"+after,styleRest);   // .whisper .yell .sing
        if(!style.empty()){rest=styleRest;return style;}
        rest=after;return L"normal";
    }
    if(t.empty()||t[0]!=L'!')return L"";
    size_t sp=t.find_first_of(L" \t");
    std::wstring cmd=lower(t.substr(1,sp==std::wstring::npos?std::wstring::npos:sp-1));
    rest=sp==std::wstring::npos?L"":t.substr(sp+1);
    if(cmd==L"tts"||cmd==L"say")return L"normal";
    if(cmd==L"whisper")return L"whisper";
    if(cmd==L"yell"||cmd==L"scream"||cmd==L"shout")return L"yell";
    if(cmd==L"sing")return L"sing";
    return L"";
}
// What a chat bubble should show for a voice command: the words, without "!tts".
std::wstring withoutTags(std::wstring t){
    for(size_t open;(open=t.find(L'['))!=std::wstring::npos;){
        size_t close=t.find(L']',open);
        if(close==std::wstring::npos||close-open>40)break;
        t.erase(open,close-open+1);
    }
    std::wstring out;
    for(wchar_t c:t)if(!(c==L' '&&(out.empty()||out.back()==L' ')))out+=c;
    while(!out.empty()&&out.back()==L' ')out.pop_back();
    return out;
}
std::wstring voiceShown(const std::wstring& text){
    std::wstring rest;
    return voiceCommand(text,rest).empty()?text:withoutTags(rest);
}
// A small log of what happened to each line (%LOCALAPPDATA%\Upcast\voice.log), for "why
// wasn't that read?". Kept under 256 KB; the old half is dropped.
void voiceLog(const std::wstring& what){
    static std::wstring path=voiceFolder()+L"\\voice.log";
    SYSTEMTIME t;GetLocalTime(&t);
    wchar_t stamp[32];swprintf(stamp,32,L"%02d:%02d:%02d ",t.wHour,t.wMinute,t.wSecond);
    std::wstring w=stamp+what;
    std::string line(WideCharToMultiByte(CP_UTF8,0,w.c_str(),int(w.size()),nullptr,0,nullptr,nullptr),'\0');
    WideCharToMultiByte(CP_UTF8,0,w.c_str(),int(w.size()),line.data(),int(line.size()),nullptr,nullptr);
    line+="\r\n";
    HANDLE f=CreateFileW(path.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return;
    LARGE_INTEGER size{};GetFileSizeEx(f,&size);
    DWORD wrote=0;WriteFile(f,line.data(),DWORD(line.size()),&wrote,nullptr);CloseHandle(f);
    if(size.QuadPart>256*1024){
        std::string all;
        if(HANDLE r=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);r!=INVALID_HANDLE_VALUE){
            all.resize(size_t(size.QuadPart)+line.size());DWORD got=0;ReadFile(r,all.data(),DWORD(all.size()),&got,nullptr);all.resize(got);CloseHandle(r);
            size_t cut=all.find('\n',all.size()/2);
            if(cut!=std::string::npos)all.erase(0,cut+1);
            if(HANDLE w=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,0,nullptr);w!=INVALID_HANDLE_VALUE){
                WriteFile(w,all.data(),DWORD(all.size()),&got,nullptr);CloseHandle(w);
            }
        }
    }
}
void voiceQueue(VoiceLine line,bool skipCooldown){
    if(!voiceOn)return;
    line.text=voiceClean(line.text);
    std::wstring who=line.name+L": ";
    if(line.text.empty()){voiceLog(L"skip   "+who+L"nothing to read");return;}
    if(!voiceAllowed(line.text)||!voiceAllowed(line.name)){voiceLog(L"skip   "+who+L"blocked word");return;}
    ULONGLONG now=nowMs();
    if(line.viewer.rfind(L"~test~",0)==0)skipCooldown=true;   // the panel's test chat
    if(!skipCooldown&&!line.gift){
        auto it=voiceLastFrom.find(line.viewer);
        ULONGLONG wait=voiceAll?20000:12000;
        if(it!=voiceLastFrom.end()&&now-it->second<wait){voiceLog(L"skip   "+who+L"too soon after their last line");return;}
    }
    voiceLastFrom[line.viewer]=now;
    if(line.gift){
        // Thanks for gifts go ahead of chat, in the order the gifts came (not newest first).
        // A gift storm can't tie the voices up for minutes: past 12 waiting, more are skipped.
        auto chat=std::find_if(voiceWaiting.begin(),voiceWaiting.end(),[](const VoiceLine& l){return !l.gift;});
        if(chat-voiceWaiting.begin()>=12){voiceLog(L"skip   "+who+L"too many gifts waiting");return;}
        voiceWaiting.insert(chat,line);
    }else{if(voiceWaiting.size()>=6){voiceLog(L"skip   "+who+L"queue full");return;}voiceWaiting.push_back(line);}
    voiceLog(L"queue  "+who+L"["+line.style+L"] "+line.text);
    voiceNote.clear();
    updatePanel();
}
// Every chat line and gift passes through here (from crowdTick), viewers on or off.
void voiceHear(const LiveEvent& e){
    if(!voiceOn)return;
    if(e.kind==2){
        std::wstring rest,style=voiceCommand(e.text,rest);
        if(style.empty()){
            std::wstring arg;
            if(!voiceAll||!commandOf(e.text,arg).empty()){
                if(e.id.rfind(L"~test~",0)==0){   // the panel's test chat: say why nothing happened
                    voiceNote=!voiceAll?L"Not read: start with a dot, or pick All chat":L"Not read: that's a chat command";
                    voiceNoteAt=nowMs();voiceLog(L"skip   "+e.name+L": "+voiceNote.substr(10));
                    SetTimer(controls,9,8100,nullptr);updatePanel();
                }
                return;
            }
            style=L"normal";rest=e.text;
        }
        voiceQueue({e.id,e.name,rest,style},false);
    }else if(e.kind==3&&e.amount>=5){
        static const wchar_t* lines[]={L"I just sent a %s!",L"Here, take this %s!",L"A %s, just for you!",L"Surprise! A %s!"};
        std::wstring gift=e.text.empty()?L"gift":e.text;
        wchar_t buf[200];
        if(e.count>1)swprintf(buf,200,L"I just sent %d %ss!",e.count,gift.c_str());
        else swprintf(buf,200,lines[nameHash(e.id+std::to_wstring(nowMs()/1000),L"giftline")%std::size(lines)],gift.c_str());
        voiceQueue({e.id,e.name,buf,L"gift",true},true);
    }
}
bool elevenUsable(){
    return !voiceKey.empty()&&elevenState!=L"badkey"&&elevenState!=L"nocredits"&&(elevenLimit<=0||elevenUsed<elevenLimit-voiceMaxChars*2);
}
bool localWanted(){return voiceOn&&(voiceEngine!=1||!elevenUsable());}
// With ElevenLabs the local voices are the backup; otherwise they read chat.
std::wstring localFilesNote(int engine,const std::wstring& reason,bool full){
    std::wstring s=(engine==1?L"Backup voices can't load: ":L"Free voices can't load: ")+(full?reason:reason.substr(0,34));
    return full?s+L". Reinstall Upcast to fix it.":s;
}
// What the panel says when the helper reports on local voices (never shown on stream).
std::wstring localToast(const std::wstring& state,const std::wstring& why,ULONGLONG& ms,bool& warn){
    warn=false;ms=4000;
    if(state==L"loading"){ms=0;return why==L"fallback"?L"ElevenLabs didn't make a line  ·  loading free voices…":L"Loading free voices…";}
    if(state==L"ready")return why==L"fallback"?L"Free voices ready  ·  reading that line with them":L"Free voices ready";
    if(state==L"off")return L"Free voices unloaded  ·  memory freed";
    if(state==L"error"){warn=true;ms=8000;return L"Free voices couldn't load: "+why.substr(0,40);}
    return L"";
}
void voiceStopPlaying(){
    if(voicePlayingPath.empty())return;
    PlaySoundW(nullptr,nullptr,0);
    DeleteFileW(voicePlayingPath.c_str());
    if(Walker* w=findWalker(voicePlayingViewer))w->talkUntil=0;
    voicePlayingPath.clear();voicePlayingViewer.clear();voicePlayingUntil=0;
}
void voiceSkip(){voiceStopPlaying();updatePanel();}
void voiceClear(){
    voiceStopPlaying();voiceWaiting.clear();
    for(auto& c:voiceReady)DeleteFileW(c.path.c_str());
    voiceReady.clear();updatePanel();
}
// A new streamer: the last LIVE's chat isn't read out. Lines waiting, ready or being made are
// dropped (a clip still being made is thrown away when it arrives).
void voiceForget(){voiceSent.clear();voiceLastFrom.clear();voiceClear();}
void setVoiceOn(bool on){
    if(on&&!voicesInstalled()){MessageBeep(MB_ICONWARNING);return;}
    if(voiceOn==on)return;
    voiceOn=on;
    if(!on)voiceClear();
    restartVoice();
    restartLive();   // the chat helper runs while viewers or voice are on
    changed();
}
void setVoiceKey(const std::wstring& key){
    keyUnread=false;voiceKey=key;elevenState=key.empty()?L"none":L"checking";elevenUsed=elevenLimit=0;
    elevenVoiceCount=-1;elevenAdded=0;elevenRefreshing=!key.empty();
    voiceSend(L"key\t"+key);
    changed();
}
// The saved key couldn't be decrypted at startup (rare): try again every 3 s for a minute.
void retryKey(){
    static int tries=0;
    if(!keyUnread){KillTimer(output,11);return;}
    std::wstring key=unprotectKey(keyStored);
    if(!key.empty()){KillTimer(output,11);voiceLog(L"key read on retry "+std::to_wstring(tries+1));setVoiceKey(key);return;}
    if(++tries>=20){KillTimer(output,11);voiceLog(L"saved ElevenLabs key could not be read (kept in settings)");}
}
// Reloads the account's voice list, for voices just added on the ElevenLabs website.
void refreshVoices(){
    if(!voiceOn||!voiceHelper.running()||voiceKey.empty()){MessageBeep(MB_ICONWARNING);return;}
    elevenRefreshing=true;voiceSend(L"voices");updatePanel();
}
// Called every frame from tick(): helper replies, sending, playback.
void voiceTick(){
    auto inbox=voiceHelper.take();
    bool panelNeeds=false;
    for(auto& f:inbox){
        if(f.empty())continue;
        if(f[0]==L"started"){if(!voiceKey.empty())voiceSend(L"key\t"+voiceKey);voiceSent.clear();localSent=-1;localState=L"off";localFilesProblem.clear();}
        else if(f[0]==L"localfiles"&&f.size()>=2){
            localFilesProblem=f[1]==L"ok"?L"":f.size()>2&&!f[2].empty()?f[2]:L"unknown problem";
            if(!localFilesProblem.empty()){
                voiceLog(L"local voices check: "+localFilesProblem);
                panelToast(localFilesNote(voiceEngine,localFilesProblem,true),12000,true);
            }
            panelNeeds=true;
        }
        else if(f[0]==L"local"&&f.size()>=2){
            localState=f[1];localDetail=f.size()>2?f[2]:L"";
            if(localState==L"ready")localFilesProblem.clear();   // it loaded after all (downloaded)
            ULONGLONG ms;bool warn;std::wstring t=localToast(localState,localDetail,ms,warn);
            if(!t.empty())panelToast(t,ms,warn);
            panelNeeds=true;
        }
        else if(f[0]==L"stopped"){if(!voiceSent.empty())voiceLog(L"helper stopped with lines in progress");voiceSent.clear();}
        else if(f[0]==L"voices"&&f.size()>=2){
            elevenRefreshing=false;
            if(f[1]!=L"error"){elevenVoiceCount=_wtoi(f[1].c_str());elevenAdded=f.size()>2?_wtoi(f[2].c_str()):0;}
            panelNeeds=true;
        }
        else if(f[0]==L"status"&&f.size()>=2){voiceState=f[1];voiceDetail=f.size()>2?f[2]:L"";panelNeeds=true;}
        else if(f[0]==L"eleven"&&f.size()>=4){
            if(f[1]!=L"ok"&&f[1]!=L"none")voiceLog(L"ElevenLabs: "+f[1]+(f.size()>5?L" "+f[5]:L""));
            elevenState=f[1];
            if(f[1]==L"ok"){elevenUsed=_wtoi64(f[2].c_str());elevenLimit=_wtoi64(f[3].c_str());}
            panelNeeds=true;
        }else if(f[0]==L"audio"&&f.size()>=4){
            auto it=voiceSent.find(f[1]);
            if(it!=voiceSent.end()){
                if(voiceOn)voiceReady.push_back({it->second.viewer,f[2],it->second.text,_wtoi(f[3].c_str())});
                else DeleteFileW(f[2].c_str());
                voiceSent.erase(it);
            }else DeleteFileW(f[2].c_str());
            panelNeeds=true;
        }else if(f[0]==L"fail"&&f.size()>=2){
            voiceLog(L"failed "+(f.size()>2?f[2]:L"")+(voiceSent.count(f[1])?L" ("+voiceSent[f[1]].name+L")":L""));
            voiceSent.erase(f[1]);panelNeeds=true;
        }
    }
    if(voiceHelper.running()&&int(localWanted())!=localSent){   // load or unload local voices
        localSent=localWanted();voiceSend(localSent?L"local\ton":L"local\toff");
    }
    if(!voiceOn){if(panelNeeds)updatePanel();return;}
    // A line the helper never answers (it hung, or the network stalled) can't block the rest.
    for(auto it=voiceSent.begin();it!=voiceSent.end();){
        if(nowMs()-it->second.sentAt>45000){voiceLog(L"gave up  "+it->second.name+L": no answer in 45 s");it=voiceSent.erase(it);panelNeeds=true;}
        else ++it;
    }
    // Keep two lines in the works, so the next one is usually ready when one ends.
    while(voiceHelper.running()&&voiceSent.size()+voiceReady.size()<2&&!voiceWaiting.empty()){
        VoiceLine line=voiceWaiting.front();voiceWaiting.pop_front();
        std::wstring kind,sex;lookOf(line.viewer,kind,sex);
        bool eleven=(voiceEngine==1||(voiceEngine==2&&line.gift))&&elevenUsable();
        std::wstring id=L"v"+std::to_wstring(++voiceCounter);
        line.sentAt=nowMs();voiceSent[id]=line;
        std::wstring text=line.text;for(auto& c:text)if(c==L'\t'||c==L'\n'||c==L'\r')c=L' ';
        voiceLog(L"make   "+line.name+L" with "+(eleven?L"ElevenLabs":voiceEngine!=0&&!voiceKey.empty()?L"local voice (ElevenLabs unavailable: "+elevenState+L")":L"local voice")+L", "+kind+L" "+sex);
        voiceSend(L"say\t"+id+L"\t"+(eleven?L"eleven":L"kokoro")+L"\t"+kind+L"\t"+sex+L"\t"+line.viewer+L"\t"+
                  std::to_wstring(std::max(voiceVolume,100))+L"\t"+line.style+L"\t"+text);
        panelNeeds=true;
    }
    ULONGLONG now=nowMs();
    if(!voicePlayingPath.empty()&&now>=voicePlayingUntil){voiceStopPlaying();panelNeeds=true;}
    if(voicePlayingPath.empty()&&!voiceReady.empty()){
        VoiceClip c=voiceReady.front();voiceReady.pop_front();
        if(PlaySoundW(c.path.c_str(),nullptr,SND_FILENAME|SND_ASYNC|SND_NODEFAULT)){
            voicePlayingPath=c.path;voicePlayingViewer=c.viewer;voicePlayingUntil=now+c.ms+200;
            voiceLog(L"play   "+c.text+L" ("+std::to_wstring(c.ms)+L" ms)");
            if(Walker* w=findWalker(c.viewer)){
                w->talkUntil=voicePlayingUntil;
                say(*w,withoutTags(c.text));w->saidFor=std::max<ULONGLONG>(w->saidFor,c.ms+900);
                dirty=true;
            }
        }else{voiceLog(L"failed to play "+c.path);DeleteFileW(c.path.c_str());}
        panelNeeds=true;
    }
    if(panelNeeds)updatePanel();
}
// An API key from the clipboard: one token of printable ASCII, the length of a real key.
std::wstring clipboardKey(HWND owner){
    std::wstring t;
    if(OpenClipboard(owner)){
        if(HANDLE h=GetClipboardData(CF_UNICODETEXT))if(auto p=(const wchar_t*)GlobalLock(h)){t=p;GlobalUnlock(h);}
        CloseClipboard();
    }
    while(!t.empty()&&iswspace(t.back()))t.pop_back();
    while(!t.empty()&&iswspace(t.front()))t.erase(0,1);
    if(t.size()<20||t.size()>200)return L"";
    for(wchar_t c:t)if(c<33||c>126)return L"";
    return t;
}
// The Test voice button: a viewer says something silly.
void testVoice(){
    static int step=0;
    static const std::pair<const wchar_t*,const wchar_t*> lines[]={
        {L"normal",L"lol chat, did you see that?"},{L"yell",L"THIS STREAM IS AMAZING"},
        {L"normal",L"I have been waiting here for three hours. Where are my snacks?"},
        {L"whisper",L"psst. I think the streamer can hear us."},{L"normal",L"gg, that was actually insane"},
        {L"sing",L"la la la, can we get a W in the chat"}};
    auto& l=lines[step++%std::size(lines)];
    // A new test character each press: men and women in turn, and a different type each
    // time, so the test shows the range of voices instead of one viewer's voice.
    static std::wstring lastKind;
    std::wstring id,kind,sex;
    for(int tries=0;tries<200;tries++){
        id=testName();lookOf(id,kind,sex);
        if((sex==L"female")==(step%2==0)&&kind!=lastKind)break;
    }
    lastKind=kind;
    if(viewersOn)dropViewer(id,id,L"",true,false);
    voiceQueue({id,id,l.second,l.first},true);
}
