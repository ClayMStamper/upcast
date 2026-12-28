// Chosen avatars: a chat message naming one ("knight", "wolf") swaps the sender to it, and it
// stays theirs on later streams (avatar-choices.txt next to layout.ini). The words are the look
// names plus the WORDS lines in avatars\manifest.txt.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
#include <map>
// A style is a look, or a look with one head: "knight", "beast:heads_wolf".
namespace picks{
    std::vector<std::pair<std::wstring,std::wstring>> words;   // word, style; filled from the manifest
    std::mutex lock;                              // choices: chat writes them, the character builder reads
    std::map<std::wstring,std::wstring> choices;  // viewer id -> style
    std::wstring file;
}
std::wstring chosenStyle(const std::wstring& id){
    std::lock_guard<std::mutex> hold(picks::lock);
    auto it=picks::choices.find(id);return it==picks::choices.end()?std::wstring():it->second;
}
// The style a message asks for: the last avatar word in it, as a whole word (or its plural),
// never one inside an @name. Empty when there is none.
std::wstring styleAsked(const std::wstring& text){
    std::wstring found,word;bool mention=false;
    for(size_t i=0;i<=text.size();i++){
        wchar_t c=i<text.size()?text[i]:L' ';
        if(iswalnum(c)||c==L'_'){word+=wchar_t(towlower(c));continue;}
        if(!word.empty()&&!mention)for(auto& [w,style]:picks::words)if(word==w||word==w+L"s")found=style;
        word.clear();
        if(c==L'@')mention=true;else if(iswspace(c))mention=false;
    }
    return found;
}
void loadPicks(const std::wstring& folder){
    std::lock_guard<std::mutex> hold(picks::lock);
    picks::file=folder+L"\\avatar-choices.txt";picks::choices.clear();
    FILE* f=_wfopen(picks::file.c_str(),L"rb");
    if(!f)return;
    std::string all;char b[4096];size_t n;
    while((n=fread(b,1,sizeof(b),f))>0)all.append(b,n);
    fclose(f);
    for(size_t a=0;a<all.size();){
        size_t e=all.find('\n',a);if(e==std::string::npos)e=all.size();
        std::string line=all.substr(a,e-a);a=e+1;
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        size_t tab=line.find('\t');
        if(tab!=std::string::npos&&tab&&tab+1<line.size())picks::choices[fromUtf8(line.substr(0,tab))]=fromUtf8(line.substr(tab+1));
    }
}
// Remembers a viewer's choice. True when it changes anything.
bool choose(const std::wstring& id,const std::wstring& style){
    if(id.empty()||style.empty())return false;
    std::lock_guard<std::mutex> hold(picks::lock);
    auto it=picks::choices.find(id);
    if(it!=picks::choices.end()&&it->second==style)return false;
    if(it==picks::choices.end()&&picks::choices.size()>=5000)picks::choices.erase(picks::choices.begin());
    picks::choices[id]=style;
    if(picks::file.empty())return true;
    std::wstring all;
    for(auto& [who,what]:picks::choices)all+=who+L"\t"+what+L"\n";
    std::string utf8(WideCharToMultiByte(CP_UTF8,0,all.data(),int(all.size()),nullptr,0,nullptr,nullptr),0);
    WideCharToMultiByte(CP_UTF8,0,all.data(),int(all.size()),utf8.data(),int(utf8.size()),nullptr,nullptr);
    std::wstring next=picks::file+L".new";
    if(FILE* f=_wfopen(next.c_str(),L"wb")){
        bool whole=fwrite(utf8.data(),1,utf8.size(),f)==utf8.size();
        if(!fclose(f)&&whole)MoveFileExW(next.c_str(),picks::file.c_str(),MOVEFILE_REPLACE_EXISTING);
    }
    return true;
}
