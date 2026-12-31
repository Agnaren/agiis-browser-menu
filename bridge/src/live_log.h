#pragma once
#include <deque>
#include <string_view>
#include <cctype>

namespace live_log {
struct Line { std::string stamp, source, text; };
struct Tail {
    std::wstring path;
    std::string source, pending;
    uint64_t pos=0, serial=0;
    bool opened=false;
    Tail(std::wstring path_,std::string source_):path(std::move(path_)),source(std::move(source_)){}
    void poll(std::vector<Line>& out){
        HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE)return;
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(h,&info)){CloseHandle(h);return;}
        uint64_t size=uint64_t(info.nFileSizeHigh)<<32|info.nFileSizeLow;
        uint64_t id=uint64_t(info.nFileIndexHigh)<<32|info.nFileIndexLow;
        if(!opened||id!=serial||pos>size){
            pending.clear();pos=size>16384?size-16384:0;serial=id;opened=true;
        }
        LARGE_INTEGER at{};at.QuadPart=pos;
        char chunk[16384];DWORD n=0;
        if(pos<size && SetFilePointerEx(h,at,nullptr,FILE_BEGIN)&&ReadFile(h,chunk,sizeof chunk,&n,nullptr)){
            pending.append(chunk,n);pos+=n;
        }
        CloseHandle(h);
        size_t begin=0;
        for(;;){
            const size_t end=pending.find('\n',begin);
            if(end==std::string::npos)break;
            auto row=pending.substr(begin,end-begin);begin=end+1;
            if(row.size()<24||row[4]!='-'||row[13]!=':')continue;
            for(char& ch:row)if(static_cast<unsigned char>(ch)<32||ch==127)ch=' ';
            out.push_back({row.substr(0,23),source,row.substr(24)});
        }
        pending.erase(0,begin);
        if(pending.size()>4096)pending.clear();
    }
};
inline std::string origin(const Line& row){
    auto& s=row.text;
    if(s.starts_with("[Flipper]")) return "Flipper";
    if(s.starts_with("[Browser]")) return "Browser";
    if(s.starts_with("id=")){
        uint32_t id=0;
        if(std::from_chars(s.data()+3,s.data()+s.size(),id).ec==std::errc{} && id)
            return menu_trace::origin(id);
    }
    return row.source=="GAME"?"In-game":"ViceLink";
}
inline bool word(const std::string& s,std::string_view w){  // whole words: "SENT" is not in "PRESENT"
    const auto letter=[&](size_t i){return i<s.size() && std::isalpha(static_cast<unsigned char>(s[i]));};
    for(size_t i=s.find(w);i!=s.npos;i=s.find(w,i+1))if(!(i && letter(i-1)) && !letter(i+w.size()))return true;
    return false;
}
inline std::string level(std::string s){
    for(char& c:s)c=char(std::toupper(static_cast<unsigned char>(c)));
    if(s.starts_with("SESSION"))return "STATE";
    for(auto err:{"ERROR","FAILED","TIMEOUT","INVALID","EXCEPTION","OUT OF SYNC","CRASH","VERSION MISMATCH","COULD NOT","DIDN'T LOAD","NO LIVE ENTITY"})
        if(s.find(err)!=s.npos)return "ERROR";
    for(auto warn:{"REFUSED","BLOCKED","WARN","UNAVAILABLE","UNCONFIRMED","NOT OBSERVED","DISCONNECTED","TRACKER FULL","CAN'T","UNTRACKED","AMBIGUOUS","NOT READY","SLOTS FULL","NO LONGER EXISTS","NO GAME HEARTBEAT"})
        if(s.find(warn)!=s.npos)return "WARN";
    if(s.find("PENDING")!=s.npos||s.find("QUEUED")!=s.npos)return "WAIT";
    for(auto ok:{"ACCEPTED","DONE","VERIFIED","SELECTION HELD"})
        if(word(s,ok))return "RESULT";
    if(s.find("REQUEST")!=s.npos||word(s,"SENT"))return "SEND";
    return "STATE";
}
inline int run(const std::wstring& dir,const std::wstring& data,DWORD pid){
    SetConsoleTitleW(L"ViceLink | Live logs");
    HANDLE parent=OpenProcess(SYNCHRONIZE,FALSE,pid);
    if(!parent)return 1;
    Tail game(dir+L"\\..\\AgiisBrowserMenu.log","GAME"),bridge(data+L"\\BrowserBridge.log","LINK");
    std::deque<Line> history;
    bool warnings=false, refresh=true;
    const char* const names[]={"All sources","Flipper","Browser","In-game"};
    int filter=0;
    const auto visible=[&](const Line& row){
        if(filter && origin(row)!=names[filter])return false;
        auto category=level(row.text);
        return !warnings || category=="WARN" || category=="ERROR";
    };
    while(WaitForSingleObject(parent,140)==WAIT_TIMEOUT){
        if(_kbhit()){
            const int k=_getch()|32;
            if(k=='q')break;
            if(k>='0' && k<='3'){filter=k-'0';refresh=true;}
            if(k=='w'){warnings=!warnings;refresh=true;}
            if(k=='c'){history.clear();refresh=true;}
        }
        std::vector<Line> lines;
        game.poll(lines);bridge.poll(lines);
        std::stable_sort(lines.begin(),lines.end(),[](const auto& a,const auto& b){return a.stamp<b.stamp;});
        if(!refresh&&lines.empty())continue;
        const auto print=[&](const Line& row){
            if(!visible(row))return;
            const auto source=origin(row), category=level(row.text);
            const char* color=category=="ERROR"?"\x1b[1;91m":category=="WARN"?"\x1b[1;93m":category=="RESULT"?"\x1b[92m":category=="SEND"?"\x1b[96m":"\x1b[37m";
            const char* tint=source=="Flipper"?"\x1b[38;5;214m":source=="Browser"?"\x1b[96m":source=="In-game"?"\x1b[95m":"\x1b[94m";
            std::string_view message=row.text;
            if(message.starts_with("[Browser] ")||message.starts_with("[Flipper] "))message.remove_prefix(10);
            std::cout<<"  \x1b[90m"<<row.stamp.substr(11)<<"  "<<tint<<source<<std::string(10-source.size(),' ')
                <<"\x1b[90m"<<(row.source=="GAME"?"GAME  ":"LINK  ")<<color<<category<<std::string(8-category.size(),' ')<<message<<"\x1b[0m\n";
        };
        for(const auto& line:lines){history.push_back(line);if(history.size()>240)history.pop_front();}
        if(refresh){
            std::cout<<"\x1b[2J\x1b[H\x1b[1;95m  VICE\x1b[96mLINK   /   LIVE   \x1b[97m"<<names[filter]<<(warnings?"   Warnings + errors":"")
                <<"\x1b[0m\n  0 All    1 Flipper    2 Browser    3 In-game    W Issues    C Clear    Q Close"
                <<"\n  TIME          SOURCE    FROM  STATUS  EVENT\n";
            size_t left=16;
            auto start=history.end();
            while(start!=history.begin()&&left){--start;if(visible(*start))--left;}
            for(auto it=start;it!=history.end();++it)print(*it);
            refresh=false;
        }else for(const auto& line:lines)print(line);
        std::cout<<std::flush;
    }
    CloseHandle(parent);return 0;
}
inline bool launch(const wchar_t* exe){
    static HANDLE window=nullptr;
    if(window && WaitForSingleObject(window,0)==WAIT_TIMEOUT)return true;
    if(window){CloseHandle(window);window=nullptr;}
    std::wstring args=L"\""+std::wstring(exe)+L"\" --live-log "+std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW start{};start.cb=sizeof start;
    PROCESS_INFORMATION child{};
    if(!CreateProcessW(exe,args.data(),nullptr,nullptr,FALSE,CREATE_NEW_CONSOLE,nullptr,nullptr,&start,&child))return false;
    CloseHandle(child.hThread);window=child.hProcess;return true;
}
} // namespace live_log
