// ---- Node helper processes ------------------------------------------------------
// One small Node.js script per job (live\*.mjs). Upcast starts it while it's wanted,
// restarts it if it stops, and talks to it with tab-separated lines on stdin/stdout.
// Closing Upcast, even by a crash, ends it too (a kill-on-close job).
#include <atomic>
#include <deque>
#include <functional>

std::wstring exeFolder(){
    wchar_t p[MAX_PATH]{};GetModuleFileNameW(nullptr,p,MAX_PATH);
    std::wstring s=p;return s.substr(0,s.find_last_of(L"\\/"));
}
std::wstring fromUtf8(const std::string& s){
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0);
    std::wstring w(n,0);if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),w.data(),n);return w;
}
std::wstring findNode(){
    // Setup ships its own Node.js next to the helpers; a separately installed one also works.
    std::wstring own=exeFolder()+L"\\live\\node.exe";
    if(GetFileAttributesW(own.c_str())!=INVALID_FILE_ATTRIBUTES)return own;
    wchar_t p[MAX_PATH]{};
    if(SearchPathW(nullptr,L"node.exe",nullptr,MAX_PATH,p,nullptr))return p;
    for(auto base:{L"ProgramFiles",L"ProgramFiles(x86)",L"LOCALAPPDATA"}){
        wchar_t dir[MAX_PATH]{};
        if(!GetEnvironmentVariableW(base,dir,MAX_PATH))continue;
        std::wstring c=std::wstring(dir)+(wcscmp(base,L"LOCALAPPDATA")?L"\\nodejs\\node.exe":L"\\Programs\\nodejs\\node.exe");
        if(GetFileAttributesW(c.c_str())!=INVALID_FILE_ATTRIBUTES)return c;
    }
    return L"";
}

struct NodeHelper{
    std::wstring script;                       // file in live\, e.g. L"spotify.mjs"
    std::wstring args;                         // after the script on its command line (set under lock; safe characters only)
    std::atomic<bool> want{false};             // set by the owner; to stop a running helper, clear it and restart()
    std::mutex lock;
    std::vector<std::vector<std::wstring>> inbox;   // lines from the helper, plus {"started"} and {"stopped"}
    HANDLE process{},input{};
    unsigned generation=0;
    bool dropOld=false;                        // lines a replaced process prints after restart() are dropped
    // Lines waiting to go to the helper. A writer thread sends them, so a helper that stops
    // reading (busy, or stuck) can never block Upcast: past 1 MB, new lines are dropped.
    std::deque<std::string> outbox;size_t outboxBytes=0,dropped=0;
    HANDLE wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);

    explicit NodeHelper(std::wstring file):script(std::move(file)){}

    void send(const std::wstring& line){
        int n=WideCharToMultiByte(CP_UTF8,0,line.data(),(int)line.size(),nullptr,0,nullptr,nullptr);
        std::string u(n,0);WideCharToMultiByte(CP_UTF8,0,line.data(),(int)line.size(),u.data(),n,nullptr,nullptr);
        u+='\n';
        std::lock_guard<std::mutex> hold(lock);
        if(!input)return;
        if(outboxBytes+u.size()>(1<<20)){dropped++;return;}
        outboxBytes+=u.size();outbox.push_back(std::move(u));
        SetEvent(wake);
    }
    // Stops the running helper; it starts again if still wanted.
    void restart(){
        std::lock_guard<std::mutex> hold(lock);
        generation++;
        if(process)TerminateProcess(process,0);
    }
    std::vector<std::vector<std::wstring>> take(){
        std::vector<std::vector<std::wstring>> got;
        std::lock_guard<std::mutex> hold(lock);got.swap(inbox);return got;
    }
    bool running(){std::lock_guard<std::mutex> hold(lock);return process!=nullptr;}
    // A line as if from the helper (status changes made by Upcast itself).
    void post(std::vector<std::wstring> f){std::lock_guard<std::mutex> hold(lock);if(inbox.size()<400)inbox.push_back(std::move(f));}

    void start(){
        std::thread([this]{
            HANDLE job=CreateJobObjectW(nullptr,nullptr);
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
            limit.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if(job)SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limit,sizeof(limit));
            std::atomic<unsigned> current{0};   // the generation of the process being read
            auto note=[&](std::vector<std::wstring> f){
                std::lock_guard<std::mutex> hold(lock);
                if(dropOld&&current!=generation)return;
                if(inbox.size()<400)inbox.push_back(std::move(f));
            };
            for(;;){
                if(!want){Sleep(300);continue;}
                unsigned gen;std::wstring extra;{std::lock_guard<std::mutex> hold(lock);gen=generation;extra=args;}
                current=gen;
                std::wstring node=findNode(),dir=exeFolder()+L"\\live",path=dir+L"\\"+script;
                if(node.empty()){note({L"status",L"error",L"Node.js not found"});Sleep(4000);continue;}
                if(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES){note({L"status",L"error",L"live\\"+script+L" missing"});Sleep(4000);continue;}
                SECURITY_ATTRIBUTES inherit{sizeof(inherit),nullptr,TRUE};
                HANDLE outRead{},outWrite{},inRead{},inWrite{};
                if(!CreatePipe(&outRead,&outWrite,&inherit,0)||!CreatePipe(&inRead,&inWrite,&inherit,0)){Sleep(4000);continue;}
                SetHandleInformation(outRead,HANDLE_FLAG_INHERIT,0);SetHandleInformation(inWrite,HANDLE_FLAG_INHERIT,0);
                // Hand the helper only its own two pipe ends. Without this list it would also get
                // copies of the other helpers' pipes (they start at the same moment), and then
                // Upcast never sees a helper's output close when that helper stops.
                SIZE_T listSize=0;InitializeProcThreadAttributeList(nullptr,1,0,&listSize);
                std::vector<char> listMemory(listSize);
                auto handles=(LPPROC_THREAD_ATTRIBUTE_LIST)listMemory.data();
                HANDLE pass[2]={outWrite,inRead};
                bool listed=InitializeProcThreadAttributeList(handles,1,0,&listSize)&&
                    UpdateProcThreadAttribute(handles,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,pass,sizeof(pass),nullptr,nullptr);
                STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
                si.StartupInfo.hStdOutput=outWrite;si.StartupInfo.hStdError=outWrite;si.StartupInfo.hStdInput=inRead;
                si.lpAttributeList=listed?handles:nullptr;
                PROCESS_INFORMATION pi{};
                std::wstring cmd=L"\""+node+L"\" \""+path+L"\""+(extra.empty()?L"":L" "+extra);
                BOOL ok=CreateProcessW(node.c_str(),cmd.data(),nullptr,nullptr,TRUE,
                    CREATE_NO_WINDOW|CREATE_SUSPENDED|BELOW_NORMAL_PRIORITY_CLASS|(listed?EXTENDED_STARTUPINFO_PRESENT:0),
                    nullptr,dir.c_str(),&si.StartupInfo,&pi);
                if(listed)DeleteProcThreadAttributeList(handles);
                CloseHandle(outWrite);CloseHandle(inRead);
                if(!ok){CloseHandle(outRead);CloseHandle(inWrite);note({L"status",L"error",L"could not start node"});Sleep(4000);continue;}
                if(job)AssignProcessToJobObject(job,pi.hProcess);
                {
                    std::lock_guard<std::mutex> hold(lock);
                    if(gen!=generation)TerminateProcess(pi.hProcess,0);
                    process=pi.hProcess;input=inWrite;outbox.clear();outboxBytes=0;
                    inbox.push_back({L"started"});
                }
                logLine(L"helper %s started, process %lu",script.c_str(),pi.dwProcessId);
                ResumeThread(pi.hThread);CloseHandle(pi.hThread);
                // The writer: sends queued lines without holding the lock. It ends when the
                // helper does (a write to a closed pipe fails) or when told to.
                std::atomic<bool> writing{true};
                std::thread writer([this,&writing,pipe=inWrite]{
                    while(writing){
                        WaitForSingleObject(wake,250);
                        for(;;){
                            std::string next;
                            {std::lock_guard<std::mutex> hold(lock);if(outbox.empty()||!writing)break;next=std::move(outbox.front());outbox.pop_front();outboxBytes-=next.size();}
                            DWORD wrote=0;
                            if(!WriteFile(pipe,next.data(),(DWORD)next.size(),&wrote,nullptr)){writing=false;break;}
                        }
                    }
                });
                std::string pending;char chunk[4096];DWORD got=0;
                while(ReadFile(outRead,chunk,sizeof(chunk),&got,nullptr)&&got){
                    pending.append(chunk,got);
                    size_t end;
                    while((end=pending.find('\n'))!=std::string::npos){
                        std::string line=pending.substr(0,end);pending.erase(0,end+1);
                        if(!line.empty()&&line.back()=='\r')line.pop_back();
                        std::vector<std::wstring> f;size_t a=0;
                        for(;;){size_t t=line.find('\t',a);f.push_back(fromUtf8(line.substr(a,t==std::string::npos?std::string::npos:t-a)));if(t==std::string::npos)break;a=t+1;}
                        note(std::move(f));
                    }
                    if(pending.size()>65536)pending.clear();
                }
                {std::lock_guard<std::mutex> hold(lock);process=nullptr;input=nullptr;outbox.clear();outboxBytes=0;inbox.push_back({L"stopped"});}
                WaitForSingleObject(pi.hProcess,500);DWORD code=0;GetExitCodeProcess(pi.hProcess,&code);
                logLine(L"helper %s ended, exit code %ld",script.c_str(),long(code));
                TerminateProcess(pi.hProcess,0);WaitForSingleObject(pi.hProcess,2000);
                writing=false;SetEvent(wake);
                CancelSynchronousIo(writer.native_handle());   // a write stuck on a full pipe
                writer.join();
                CloseHandle(pi.hProcess);CloseHandle(outRead);CloseHandle(inWrite);
                bool restarted;{std::lock_guard<std::mutex> hold(lock);restarted=gen!=generation;}
                if(!restarted&&want){note({L"status",L"error",L"helper stopped, retrying"});Sleep(4000);}
            }
        }).detach();
    }
};
