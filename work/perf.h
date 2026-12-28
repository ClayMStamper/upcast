// Performance probe: how long each tick and each painted frame take, and how evenly ticks
// arrive. Costs a few counter reads a frame. The test suite (tests\live-suite.ps1) sends
// WM_PERFDUMP to the viewer; Upcast then writes perf.txt next to layout.ini and starts over.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
constexpr UINT WM_PERFDUMP=WM_APP+77;
namespace perf_detail{
    struct Series{
        std::vector<float> v;
        void add(float ms){if(v.size()<20000)v.push_back(ms);}
        float pct(float p)const{
            if(v.empty())return 0;
            std::vector<float> s=v;size_t i=std::min(s.size()-1,size_t(p*(s.size()-1)));
            std::nth_element(s.begin(),s.begin()+i,s.end());return s[i];
        }
        float mean()const{double t=0;for(float x:v)t+=x;return v.empty()?0:float(t/v.size());}
        float max()const{float m=0;for(float x:v)m=std::max(m,x);return m;}
    };
    Series tickMs,paintMs,gapMs,frameGapMs;
    LARGE_INTEGER hz{};double lastTick=0,lastFrame=0,since=0;
    double perfClock(){if(!hz.QuadPart)QueryPerformanceFrequency(&hz);LARGE_INTEGER c{};QueryPerformanceCounter(&c);return c.QuadPart*1000.0/hz.QuadPart;}
}
// Around tick(): the time spent and the spacing between ticks.
double perfTickStart(){
    using namespace perf_detail;
    double t=perfClock();if(!since)since=t;
    if(lastTick)gapMs.add(float(t-lastTick));
    lastTick=t;return t;
}
void perfTickEnd(double start){perf_detail::tickMs.add(float(perf_detail::perfClock()-start));}
// Around one painted frame (draw and present).
double perfPaintStart(){return perf_detail::perfClock();}
void perfPaintEnd(double start){
    using namespace perf_detail;
    double t=perfClock();paintMs.add(float(t-start));
    if(lastFrame)frameGapMs.add(float(t-lastFrame));
    lastFrame=t;
}
void perfDump(){
    using namespace perf_detail;
    std::wstring path=prefs.substr(0,prefs.find_last_of(L'\\'))+L"\\perf.txt";
    double secs=std::max(.001,(perfClock()-since)/1000);
    PROCESS_MEMORY_COUNTERS_EX mem{};mem.cb=sizeof(mem);
    GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&mem,sizeof(mem));
    wchar_t text[2048];
    auto line=[&](const wchar_t* name,const Series& s){
        wchar_t l[256];swprintf_s(l,L"%s count=%zu mean=%.2f p50=%.2f p95=%.2f p99=%.2f max=%.2f\n",
            name,s.v.size(),s.mean(),s.pct(.5f),s.pct(.95f),s.pct(.99f),s.max());
        return std::wstring(l);
    };
    swprintf_s(text,L"seconds=%.1f frameRate=%d ticksPerSec=%.1f framesPerSec=%.1f gameFramesPerSec=%.1f chromeFramesPerSec=%.1f privateMB=%.1f handles=%lu gdi=%lu user=%lu viewers=%zu scene=%d auto=%d\n",
        secs,frameRate,tickMs.v.size()/secs,paintMs.v.size()/secs,game.fresh/secs,web.fresh/secs,mem.PrivateUsage/1048576.0,
        [](){DWORD n=0;GetProcessHandleCount(GetCurrentProcess(),&n);return n;}(),
        GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS),crowd.size(),scene,automatic?1:0);
    std::wstring out=text+line(L"tick",tickMs)+line(L"tickGap",gapMs)+line(L"paint",paintMs)+line(L"frameGap",frameGapMs);
    std::string utf8(WideCharToMultiByte(CP_UTF8,0,out.c_str(),-1,nullptr,0,nullptr,nullptr),0);
    WideCharToMultiByte(CP_UTF8,0,out.c_str(),-1,utf8.data(),int(utf8.size()),nullptr,nullptr);
    if(!utf8.empty())utf8.pop_back();
    if(FILE* f=_wfopen(path.c_str(),L"wb")){fwrite(utf8.data(),1,utf8.size(),f);fclose(f);}
    game.fresh=web.fresh=0;tickMs.v.clear();gapMs.v.clear();paintMs.v.clear();frameGapMs.v.clear();since=perfClock();lastTick=lastFrame=0;
}
