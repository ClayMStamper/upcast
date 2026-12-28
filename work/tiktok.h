// ---- TikTok LIVE chat -------------------------------------------------------------
// live\tiktok.mjs (Node + the unofficial tiktok-live-connector) reads the public LIVE chat
// of the username set on the Stream page and prints one line per event. This module runs it
// while anything needs chat (viewers, voices or song requests) and turns its lines into
// LiveEvents for crowdTick() (crowd.h), which hands each one to the parts that use it.
// Only characters a TikTok handle can have, so nothing else reaches the command line.
std::wstring cleanHandle(std::wstring t){
    auto at=t.rfind(L'@');if(at!=std::wstring::npos)t=t.substr(at+1);
    auto slash=t.find_first_of(L"/?# ");if(slash!=std::wstring::npos)t=t.substr(0,slash);
    std::wstring out;
    for(wchar_t c:t)if(iswalnum(c)&&c<128||c==L'_'||c==L'.')out+=c;
    return out.substr(0,24);
}

struct LiveEvent{int kind;std::wstring id,name,text;int amount=0,count=0;};   // 0 status, 1 join, 2 chat, 3 gift, 4 like, 5 follow
std::mutex liveLock;
std::vector<LiveEvent> liveQueue;              // taken by crowdTick() each frame
std::wstring liveState=L"off",liveDetail;      // off, nouser, connecting, live, offline, error
void voiceHear(const LiveEvent& e);            // voice.h
std::wstring voiceShown(const std::wstring& text);
bool requestsListening();                      // requests.h
bool requestsHear(const LiveEvent& e,std::wstring& shown);

NodeHelper tiktok{L"tiktok.mjs"};

void liveStatus(const std::wstring& state,const std::wstring& detail){
    std::lock_guard<std::mutex> hold(liveLock);
    if(liveState==state&&liveDetail==detail)return;
    liveState=state;liveDetail=detail;
    liveQueue.push_back({0,L"",L"",L""});   // wakes the panel
}
bool chatNeeded(){return viewersOn||voiceOn||requestsListening();}
// After the username or the Characters / Voices / Requests switches change.
void restartLive(){
    std::wstring user;{std::lock_guard<std::mutex> hold(liveLock);user=tiktokUser;}
    bool want=chatNeeded()&&!user.empty();
    {std::lock_guard<std::mutex> hold(tiktok.lock);tiktok.args=cleanHandle(user);}
    tiktok.want=want;tiktok.restart();
    if(!want)liveStatus(chatNeeded()?L"nouser":L"off",L"");
}
void tiktokStart(){tiktok.dropOld=true;tiktok.start();restartLive();}
// Whether a new username is a different streamer (handles ignore case).
bool otherStreamer(const std::wstring& a,const std::wstring& b){
    if(a.size()!=b.size())return true;
    for(size_t i=0;i<a.size();i++)if(towlower(a[i])!=towlower(b[i]))return true;
    return false;
}
// A new streamer: chat from the last LIVE that hasn't been shown yet is dropped. (Run after
// restartLive(): the old connection's last lines are dropped as they arrive, see dropOld.)
void liveForget(){
    tiktok.take();
    std::lock_guard<std::mutex> hold(liveLock);
    liveQueue.clear();
    if(tiktok.want){liveState=L"connecting";liveDetail.clear();}   // not "live" for the old streamer while the new one connects
}

// Called from tick(): the helper's lines become events.
void tiktokTick(){
    for(auto& f:tiktok.take()){
        if(f[0]==L"status"&&f.size()>=2){liveStatus(f[1],f.size()>2?f[2]:L"");continue;}
        LiveEvent e{-1};
        if(f[0]==L"chat"&&f.size()>=4)e={2,f[1],f[2],f[3]};
        else if(f[0]==L"join"&&f.size()>=3)e={1,f[1],f[2],L""};
        else if(f[0]==L"gift"&&f.size()>=6)e={3,f[1],f[2],f[5],_wtoi(f[3].c_str()),_wtoi(f[4].c_str())};
        else if(f[0]==L"like"&&f.size()>=4)e={4,f[1],f[2],L"",_wtoi(f[3].c_str()),0};
        else if(f[0]==L"follow"&&f.size()>=3)e={5,f[1],f[2],L"",0,0};
        if(e.kind<0)continue;
        std::lock_guard<std::mutex> hold(liveLock);
        if(liveQueue.size()<400)liveQueue.push_back(std::move(e));
    }
}
