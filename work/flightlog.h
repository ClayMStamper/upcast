// Flight recorder: what Upcast was doing, written straight to disk, so the last lines survive a
// crash, a freeze or the power button. upcast.log sits next to layout.ini (upcast.prev.log holds
// the older part). No chat, names, window titles or keys go in it.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
#include <atomic>
#include <cstdarg>
namespace flight{
    std::mutex lock;
    HANDLE file=INVALID_HANDLE_VALUE;
    std::wstring folder;
    std::atomic<const wchar_t*> stage{L"starting"};   // what the main loop is doing right now
    std::atomic<ULONGLONG> tickAt{0};
    std::atomic<unsigned> ticks{0},slowest{0};
    // The graphics card as its driver reports it, read on a thread of its own: a driver that
    // stops answering must not stop the log.
    std::atomic<unsigned> cardTemp{0},cardLoad{0},cardEncoder{0},cardWatts{0},cardMB{0};
    std::atomic<ULONGLONG> cardAt{0};
    // Names the current step for as long as it's in scope.
    struct Stage{
        const wchar_t* before;
        Stage(const wchar_t* now):before(stage.exchange(now)){}
        ~Stage(){stage=before;}
    };
    std::wstring logPath(const wchar_t* name){return folder+L"\\"+name;}
    void open(){
        file=CreateFileW(logPath(L"upcast.log").c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
            OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr);
    }
    std::wstring lastLine(){
        HANDLE f=CreateFileW(logPath(L"upcast.log").c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
        if(f==INVALID_HANDLE_VALUE)return {};
        LARGE_INTEGER size{},from{};GetFileSizeEx(f,&size);
        from.QuadPart=std::max(0ll,size.QuadPart-1500);SetFilePointerEx(f,from,nullptr,FILE_BEGIN);
        char tail[1500];DWORD got=0;ReadFile(f,tail,sizeof(tail),&got,nullptr);CloseHandle(f);
        while(got&&(tail[got-1]=='\n'||tail[got-1]=='\r'||!tail[got-1]))got--;   // a power cut can leave zeros
        DWORD start=got;while(start&&tail[start-1]!='\n')start--;
        int n=MultiByteToWideChar(CP_UTF8,0,tail+start,int(got-start),nullptr,0);
        std::wstring line(n,0);if(n)MultiByteToWideChar(CP_UTF8,0,tail+start,int(got-start),line.data(),n);
        return line;
    }
}
void logLine(const wchar_t* format,...){
    wchar_t text[600];SYSTEMTIME t;GetLocalTime(&t);
    int n=swprintf_s(text,L"%04u-%02u-%02u %02u:%02u:%02u.%03u  ",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
    va_list args;va_start(args,format);
    _vsnwprintf_s(text+n,_countof(text)-n-2,_TRUNCATE,format,args);va_end(args);
    wcscat_s(text,L"\r\n");
    char utf8[1800];
    int bytes=WideCharToMultiByte(CP_UTF8,0,text,-1,utf8,sizeof(utf8),nullptr,nullptr)-1;
    std::lock_guard<std::mutex> hold(flight::lock);
    if(flight::file==INVALID_HANDLE_VALUE||bytes<=0)return;
    DWORD wrote=0;WriteFile(flight::file,utf8,bytes,&wrote,nullptr);
    LARGE_INTEGER size{};
    if(GetFileSizeEx(flight::file,&size)&&size.QuadPart>(2<<20)){
        CloseHandle(flight::file);
        MoveFileExW(flight::logPath(L"upcast.log").c_str(),flight::logPath(L"upcast.prev.log").c_str(),MOVEFILE_REPLACE_EXISTING);
        flight::open();
    }
}
// A failure that may repeat every frame: written when it changes, then at most every 10 s.
void logFailure(const wchar_t* where,HRESULT code,HRESULT removed){
    static HRESULT last=0;static ULONGLONG at=0;static unsigned unsaid=0;
    ULONGLONG now=nowMs();
    if(code==last&&now-at<10000){unsaid++;return;}
    logLine(L"ERROR  %s: 0x%08X, device removed reason 0x%08X, %u more like the last one",where,unsigned(code),unsigned(removed),unsaid);
    last=code;at=now;unsaid=0;
}
// The graphics card's temperature, load and power, from NVIDIA's own library when there is one.
void watchCard(){
    std::thread([]{
        HMODULE lib=LoadLibraryExW(L"nvml.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!lib)return;
        struct Use{unsigned gpu,memory;};struct Memory{unsigned long long total,free,used;};
        auto init=(int(*)())GetProcAddress(lib,"nvmlInit_v2");
        auto first=(int(*)(unsigned,void**))GetProcAddress(lib,"nvmlDeviceGetHandleByIndex_v2");
        auto temperature=(int(*)(void*,int,unsigned*))GetProcAddress(lib,"nvmlDeviceGetTemperature");
        auto use=(int(*)(void*,Use*))GetProcAddress(lib,"nvmlDeviceGetUtilizationRates");
        auto power=(int(*)(void*,unsigned*))GetProcAddress(lib,"nvmlDeviceGetPowerUsage");
        auto memory=(int(*)(void*,Memory*))GetProcAddress(lib,"nvmlDeviceGetMemoryInfo");
        auto encoder=(int(*)(void*,unsigned*,unsigned*))GetProcAddress(lib,"nvmlDeviceGetEncoderUtilization");
        void* card=nullptr;
        if(!init||!first||!temperature||!use||!power||!memory||!encoder||init()||first(0,&card))return;
        for(;;){
            unsigned v=0,period=0;Use u{};Memory m{};
            if(!temperature(card,0,&v))flight::cardTemp=v;
            if(!use(card,&u))flight::cardLoad=u.gpu;
            if(!encoder(card,&v,&period))flight::cardEncoder=v;
            if(!power(card,&v))flight::cardWatts=v/1000;
            if(!memory(card,&m))flight::cardMB=unsigned(m.used>>20);
            flight::cardAt=nowMs();
            Sleep(5000);
        }
    }).detach();
}
// One line every 5 s. A gap in these is when everything stopped.
void heartbeat(){
    std::thread([]{
        for(ULONGLONG due=nowMs()+5000;;){
            Sleep(5000);
            ULONGLONG now=nowMs(),late=now>due?now-due:0,ticked=flight::tickAt,card=flight::cardAt;
            due=now+5000;
            MEMORYSTATUSEX all{sizeof(all)};GlobalMemoryStatusEx(&all);
            PROCESS_MEMORY_COUNTERS_EX mine{};mine.cb=sizeof(mine);
            GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&mine,sizeof(mine));
            DWORD handles=0;GetProcessHandleCount(GetCurrentProcess(),&handles);
            wchar_t gpuText[120]=L"card not read";
            if(card)swprintf_s(gpuText,L"card %u C, %u%% busy, encoder %u%%, %u W, %u MB%s",flight::cardTemp.load(),flight::cardLoad.load(),
                flight::cardEncoder.load(),flight::cardWatts.load(),flight::cardMB.load(),now>card+12000?L" (DRIVER NOT ANSWERING)":L"");
            logLine(L"beat  %s%s%s  frames %u, slowest %u ms, in: %s  |  Upcast %llu MB, %lu handles, %lu GDI  |  free RAM %llu MB  |  %s",
                names[scene],sceneShowing?L"":L" (status card)",paused?L" (break)":L"",flight::ticks.exchange(0),flight::slowest.exchange(0),
                flight::stage.load(),(unsigned long long)(mine.PrivateUsage>>20),handles,GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),
                all.ullAvailPhys>>20,gpuText);
            if(ticked&&now>ticked+3000)logLine(L"STALL  Upcast's main loop has been stuck for %llu s in: %s",(now-ticked)/1000,flight::stage.load());
            if(late>2000)logLine(L"LATE  this log was held up for %llu ms: the whole PC may have paused",late);
        }
    }).detach();
}
void startFlight(const std::wstring& dataFolder){
    flight::folder=dataFolder;
    std::wstring last=flight::lastLine();
    flight::open();
    if(!last.empty()&&last.find(L"  closed")==std::wstring::npos)
        logLine(L"PREVIOUS RUN DID NOT CLOSE (crash, kill, freeze or power cut). Its last line: %s",last.c_str());
    logLine(L"started, build " __DATE__ L" " __TIME__ L", process %lu",GetCurrentProcessId());
    SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* e)->LONG{
        HMODULE module{};wchar_t path[MAX_PATH]=L"?";
        void* at=e->ExceptionRecord->ExceptionAddress;
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)at,&module))
            GetModuleFileNameW(module,path,MAX_PATH);
        const wchar_t* name=wcsrchr(path,L'\\');
        logLine(L"CRASH  exception 0x%08lX at %s+0x%llX, in: %s",e->ExceptionRecord->ExceptionCode,name?name+1:path,
            (unsigned long long)((char*)at-(char*)module),flight::stage.load());
        return EXCEPTION_CONTINUE_SEARCH;
    });
    watchCard();
    heartbeat();
}
// The last line of a run that ended properly; nothing is written after it.
void closeFlight(const wchar_t* why){
    logLine(L"closed: %s",why);
    std::lock_guard<std::mutex> hold(flight::lock);
    if(flight::file!=INVALID_HANDLE_VALUE){CloseHandle(flight::file);flight::file=INVALID_HANDLE_VALUE;}
}
