// Upcast helper and input tests: the Node helper link (stalls, crash loops, floods, text
// round trips) and fuzzing of everything that reads chat text. Needs Node.js.
// Build and run: tests\run-all.ps1 (or tests\helpercheck.cmd, then work\helpercheck.exe).
#include "../Portrait.cpp"
#include <cstdio>
#include <random>

static int failures=0;
#define CHECK(cond,what) do{if(cond)printf("  ok    %s\n",what);else{printf("  FAIL  %s\n",what);failures++;}}while(0)

// Waits for a line whose first field is `first`, collecting everything seen.
static bool waitFor(NodeHelper& h,const wchar_t* first,int ms,std::vector<std::vector<std::wstring>>* seen=nullptr){
    ULONGLONG end=nowMs()+ms;
    while(nowMs()<end){
        for(auto& f:h.take()){
            if(seen)seen->push_back(f);
            if(!f.empty()&&f[0]==first)return true;
        }
        Sleep(20);
    }
    return false;
}

static void helperStall(){
    puts("helper: a helper that stops reading its input");
    NodeHelper& h=*new NodeHelper{L"fixtures\\stall.mjs"};   // lives on, like Upcast's helpers: its thread keeps running
   h.want=true;h.start();
    CHECK(waitFor(h,L"ready",8000),"stall fixture started");
    // 4,000 lines of 300 characters: ~1.2 MB, far more than a default pipe buffer holds.
    std::wstring line(300,L'a');
    double t0=perf_detail::perfClock(),worst=0;
    std::atomic<bool> finished{false};
    std::thread writer([&]{
        for(int i=0;i<4000;i++){double a=perf_detail::perfClock();h.send(line);worst=std::max(worst,perf_detail::perfClock()-a);}
        finished=true;
    });
    for(int i=0;i<100&&!finished;i++)Sleep(50);   // up to 5 s
    double took=perf_detail::perfClock()-t0;
    char what[160];snprintf(what,sizeof what,"4,000 sends to a stalled helper return without blocking (%.0f ms, slowest send %.1f ms)",took,worst);
    CHECK(finished&&worst<50,what);
    CHECK(h.dropped>0,"past 1 MB waiting, new lines are dropped instead of piling up");
    h.want=false;h.restart();   // unblocks a stuck writer by ending the helper
    writer.join();
}

static void helperCrashLoop(){
    puts("helper: a helper that exits as soon as it starts");
    NodeHelper& h=*new NodeHelper{L"fixtures\\crash.mjs"};   // lives on, like Upcast's helpers: its thread keeps running
   h.want=true;h.start();
    std::vector<std::vector<std::wstring>> seen;
    waitFor(h,L"__never__",10000,&seen);
    int starts=0;for(auto& f:seen)if(f[0]==L"started")starts++;
    char what[120];snprintf(what,sizeof what,"restarts are paced (%d starts in 10 s; at most 4 expected)",starts);
    CHECK(starts>=1&&starts<=4,what);
    bool told=false;for(auto& f:seen)if(f[0]==L"status"&&f.size()>2&&f[2].find(L"retrying")!=std::wstring::npos)told=true;
    CHECK(told,"the panel is told the helper stopped");
    h.want=false;h.restart();Sleep(500);
}

static void helperFlood(){
    puts("helper: a helper that prints 20,000 lines at once");
    NodeHelper& h=*new NodeHelper{L"fixtures\\flood.mjs"};   // lives on, like Upcast's helpers: its thread keeps running
   h.want=true;h.start();
    // Nothing is read for 4 s (the burst takes well under a second), then one read: however
    // busy the PC is, what waited must stay capped.
    Sleep(4000);
    auto seen=h.take();
    bool done=false;for(auto& f:seen)if(f[0]==L"done")done=true;
    size_t lines=0;for(auto& f:seen)if(f[0]==L"line")lines++;
    char what[160];snprintf(what,sizeof what,"Upcast keeps up and stays bounded (%zu of 20,000 lines kept while not read; last line %s)",lines,done?"arrived":"lost");
    // Nothing reads the inbox during the burst here, so it is capped at 400: the last line is
    // only guaranteed when Upcast reads every frame. The check is that memory stays bounded.
    CHECK(lines<=400,what);
    h.want=false;h.restart();Sleep(300);
}

// A new streamer: the chat helper restarts, and lines the old process had already printed
// must not reach Upcast after the switch. Returns how many old lines arrived after restart().
static int oldLinesAfterRestart(bool dropOld){
    NodeHelper& h=*new NodeHelper{L"fixtures\\flood.mjs"};   // lives on, like Upcast's helpers
    h.dropOld=dropOld;h.want=true;h.start();
    bool flooding=false;ULONGLONG end=nowMs()+15000;
    while(nowMs()<end&&!flooding){for(auto& f:h.take())if(f[0]==L"line")flooding=true;if(!flooding)Sleep(1);}
    if(!flooding){h.want=false;h.restart();return -1;}
    h.restart();h.take();                      // what commitUser does: restart, then forget what's waiting
    int old=0;bool fresh=false;end=nowMs()+15000;
    while(nowMs()<end&&!fresh){
        for(auto& f:h.take()){if(f[0]==L"started"){fresh=true;break;}if(f[0]==L"line")old++;}
        if(!fresh)Sleep(1);
    }
    h.want=false;h.restart();Sleep(300);
    return fresh?old:-1;
}
static void helperDropOld(){
    puts("helper: a restart for a new streamer drops the old process's lines");
    // Old lines only leak when the restart lands mid-burst, so try a few times each way.
    int without=0,with=0;bool started=true;
    for(int i=0;i<4;i++){
        int a=oldLinesAfterRestart(false),b=oldLinesAfterRestart(true);
        if(a>0)without+=a;
        if(b<0)started=false;else with+=b;
    }
    printf("  info  without dropping, %d old lines arrived after the restarts\n",without);
    char what[120];snprintf(what,sizeof what,"with dropOld, no old lines after 4 restarts (%d), and the new process starts each time",with);
    CHECK(started&&with==0,what);
}

static void helperRoundTrip(){
    puts("helper: text out and back");
    NodeHelper& h=*new NodeHelper{L"fixtures\\echo.mjs"};   // lives on, like Upcast's helpers: its thread keeps running
   
    {std::lock_guard<std::mutex> hold(h.lock);h.args=L"one two";}
    h.want=true;h.start();
    std::vector<std::vector<std::wstring>> seen;
    CHECK(waitFor(h,L"args",8000,&seen),"echo fixture started");
    bool args=false;for(auto& f:seen)if(f[0]==L"args"&&f.size()==3&&f[1]==L"one"&&f[2]==L"two")args=true;
    CHECK(args,"command line arguments arrive");
    std::wstring tricky=L"emoji \U0001F3B5\U0001F525 · RTL \u05E9\u05DC\u05D5\u05DD · CJK \u6B4C\u66F2 · combining e\u0301 · quote \" and \\ backslash";
    h.send(tricky);
    seen.clear();
    bool back=waitFor(h,L"echo",5000,&seen);
    std::wstring got;for(auto& f:seen)if(f[0]==L"echo"&&f.size()>1)got=f[1];
    CHECK(back&&got==tricky,"emoji, right-to-left, CJK and combining text survive the round trip");
    // A restart with new arguments takes effect.
    {std::lock_guard<std::mutex> hold(h.lock);h.args=L"three";}
    ULONGLONG t=nowMs();h.restart();
    seen.clear();
    bool again=false;ULONGLONG end=nowMs()+8000;
    while(nowMs()<end&&!again){for(auto& f:h.take())if(f[0]==L"args"&&f.size()==2&&f[1]==L"three")again=true;Sleep(20);}
    char what[120];snprintf(what,sizeof what,"restart() brings it back with new arguments (%llu ms)",nowMs()-t);
    CHECK(again,what);
    h.want=false;h.restart();Sleep(300);
}

// Random and hostile chat text through every parser that reads it.
static void fuzzChat(){
    puts("fuzz: 200,000 random and hostile chat lines");
    std::mt19937 rng(1234);
    const wchar_t* seeds[]={L"!request",L"!sr",L"!songrequest",L"!",L"\xff01request",L".",L"..",L"!dance",L"!fight @",L"@",L"\t",L"\r\n",
        L"\u2028",L"\U0001F3B5",L"\u202E",L"\0",L"%s%n",L"\\",L"\"",L"\u200B",L"by",L" - ",L"spotify:track:",L"https://open.spotify.com/track/"};
    size_t longest=0;bool fine=true;
    for(int i=0;i<200000;i++){
        std::wstring t;
        int parts=rng()%8;
        for(int p=0;p<parts;p++){
            if(rng()%3==0)t+=seeds[rng()%std::size(seeds)];
            else{int n=rng()%40;for(int c=0;c<n;c++){wchar_t ch=wchar_t(rng()%3==0?rng()%0x80:rng()%0xFFFF);t+=ch;}}
            if(rng()%2)t+=L' ';
        }
        if(rng()%500==0)t+=std::wstring(5000+rng()%5000,L'z');
        std::wstring song,arg,shown;
        if(requests_detail::parse(t,song)){longest=std::max(longest,song.size());if(song.find_first_of(L"\t\r\n")!=std::wstring::npos&&song.size()>0){/* flat() cleans these before sending */}}
        commandOf(t,arg);
        voiceShown(t);
        cleanHandle(t);
        if(cleanHandle(t).size()>24)fine=false;
    }
    char what[120];snprintf(what,sizeof what,"no crash; song names capped (longest %zu, cap 120); handles capped at 24",longest);
    CHECK(fine&&longest<=120,what);
    std::wstring s;
    CHECK(requests_detail::parse(L"   !REQUEST    Blinding Lights   ",s)&&s==L"Blinding Lights","upper case and extra spaces");
    CHECK(requests_detail::parse(L"!sr",s)&&s.empty(),"command with no song");
    CHECK(!requests_detail::parse(L"!requestBlinding",s),"command glued to the song isn't a request");
    CHECK(!requests_detail::parse(L"I said !request x",s),"command mid-sentence isn't a request");
    CHECK(requests_detail::flat(L"a\tb\rc\nd")==L"a b c d","tabs and line breaks can't split a helper line");
    CHECK(cleanHandle(L"https://www.tiktok.com/@some.user_1/live?x=1")==L"some.user_1","handle from a pasted profile link");
    CHECK(cleanHandle(L"@bad\" & del C:\\")==L"bad","handle stops at the first space and drops quotes");
}

// Gift thanks: ahead of chat, in the order the gifts came, at most 12 waiting.
static void voiceGifts(){
    puts("voices: gift thanks order and a gift storm");
    voiceOn=true;voiceWaiting.clear();
    voiceQueue({L"~test~c1",L"Chatty",L"hello there",L"",false},true);
    for(int i=1;i<=3;i++)voiceQueue({L"~test~g"+std::to_wstring(i),L"Gifter"+std::to_wstring(i),L"thanks for the rose",L"",true},true);
    std::wstring order;for(auto& l:voiceWaiting)order+=l.name+L" ";
    CHECK(order==L"Gifter1 Gifter2 Gifter3 Chatty ","gifts are thanked in the order they came, before chat");
    for(int i=4;i<=40;i++)voiceQueue({L"~test~g"+std::to_wstring(i),L"Gifter"+std::to_wstring(i),L"thanks",L"",true},true);
    size_t gifts=0;for(auto& l:voiceWaiting)gifts+=l.gift;
    char what[100];snprintf(what,sizeof what,"a storm of 40 gifts leaves %zu waiting (cap 12), chat still queued",gifts);
    CHECK(gifts==12&&voiceWaiting.back().name==L"Chatty",what);
    voiceWaiting.clear();voiceOn=false;
}

// Character art: the decoded-sheet cache stays capped across many different viewers, and a
// character built again after its sheets were dropped looks exactly the same.
static void artCache(){
    puts("viewers: character art cache across 80 different viewers");
    unsigned cannot=0;
    auto first=buildLook(L"cache_test_viewer_0",cannot);
    bool drawn=false;for(uint32_t p:first)if(p){drawn=true;break;}
    if(!drawn){CHECK(false,"character art decodes (avatars folder next to helpercheck.exe)");return;}
    size_t peak=0;double slowest=0;
    for(int i=1;i<80;i++){
        double t=perf_detail::perfClock();
        buildLook(L"cache_test_viewer_"+std::to_wstring(i),cannot);
        slowest=std::max(slowest,perf_detail::perfClock()-t);
        peak=std::max(peak,sheetBytes);
    }
    char what[160];snprintf(what,sizeof what,"cache peaks at %.0f MB (cap %.0f MB plus one character); slowest build %.1f ms",peak/1048576.0,sheetCacheCap/1048576.0,slowest);
    CHECK(peak<=sheetCacheCap+(48u<<20),what);
    trimSheets(0);   // drop everything: the next build decodes from disk again
    CHECK(buildLook(L"cache_test_viewer_0",cannot)==first,"a character rebuilt from scratch looks the same");
}

// New viewers: asking for a character costs the drawing thread nothing; it arrives shortly.
static void asyncLooks(){
    puts("viewers: characters built off the drawing thread");
    trimSheets(0);
    double t=perf_detail::perfClock(),worst=0;
    for(int i=0;i<12;i++){double a=perf_detail::perfClock();requestLook(L"async_viewer_"+std::to_wstring(i));worst=std::max(worst,perf_detail::perfClock()-a);}
    requestLook(L"async_viewer_0");   // asked twice: built once
    size_t got=0;std::set<std::wstring> ids;
    while(perf_detail::perfClock()-t<15000&&got<12){for(auto& d:takeLooks()){got++;ids.insert(d.id);}Sleep(10);}
    Sleep(300);for(auto& d:takeLooks()){got++;ids.insert(d.id);}
    char what[160];snprintf(what,sizeof what,"12 new viewers asked for in %.2f ms total (slowest %.2f ms); all built in %.0f ms",
        0.0+worst*12,worst,perf_detail::perfClock()-t);
    CHECK(worst<5&&ids.size()==12,what);
    CHECK(got==12,"a viewer asked for twice is built once");
}

int main(){
    SetConsoleOutputCP(CP_UTF8);setvbuf(stdout,nullptr,_IONBF,0);
    // Logs and settings go to a scratch folder, never the streamer's own.
    wchar_t tmp[MAX_PATH];GetTempPathW(MAX_PATH,tmp);std::wstring scratch=std::wstring(tmp)+L"upcast-tests";
    CreateDirectoryW(scratch.c_str(),nullptr);CreateDirectoryW((scratch+L"\\Upcast").c_str(),nullptr);
    SetEnvironmentVariableW(L"LOCALAPPDATA",scratch.c_str());SetEnvironmentVariableW(L"APPDATA",scratch.c_str());
    init_apartment(apartment_type::single_threaded);   // the image decoder needs COM, as in Upcast
    voiceGifts();
    artCache();
    asyncLooks();
    helperStall();
    helperCrashLoop();
    helperFlood();
    helperRoundTrip();
    helperDropOld();
    fuzzChat();
    printf(failures?"FAIL: %d helper/input checks failed\n":"PASS: helper link and chat input (%d failures)\n",failures);
    return failures?1:0;
}
