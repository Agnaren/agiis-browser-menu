#pragma once
#include "protocol.h"
#include <cstdio>
#include <cstdarg>
namespace menu_trace {
// Command IDs are opaque to the game. Reserve one bit for logging the
// originating controller, including late results after the request timed out.
constexpr uint32_t FLIPPER = 0x80000000u;
inline const char* origin(uint32_t id){ return id & FLIPPER ? "Flipper" : "Browser"; }
inline wchar_t file[MAX_PATH]{};
inline const char* name(const carlink::Command& c) {
    using namespace carlink;
    static const char* const labels[]={"NONE","DOOR","WINDOW","LOCK","ENGINE","LIGHTS","HIGHBEAM","INTERIOR","SHOW","AUTO_LOCK","KEEP_ENGINE","AUTO_LIGHTS","CHEATS","SIGNAL","RADIO","PAINT","LIMIT","REPAIR","CLEAN","FIND","GOD","AUTO_REPAIR","INVISIBLE","NO_POLICE","AUTODRIVE","POWER","GRIP","BOOST","JUMP","FLIP","STOP","BRING","EXPLODE","CLEAR_WANTED","CHEATS_RESET","PARTS","PART","PART_STOCK","PARTS_STOCK","LOOK","SPAWN","TAKE","DO","ROOF","GEAR","ANCHOR","SIREN","STAT","STAT_BACK","BOND","MONEY","GIVE","STORY","MISSION","ARM_CLEAR","SAVE_COPY","SAVE_RESTORE","SAVE_CANCEL"};
    static_assert(std::size(labels)==OP_COUNT);
    if(c.op==OP_DO && c.index<FEATURES) return FEATURE[c.index].key;
    return c.op<OP_COUNT ? labels[c.op] : "unknown";
}
inline void write(const char* fmt,...) {
    if(!*file) return;
    const DWORD saved=GetLastError();
    SYSTEMTIME ts; GetLocalTime(&ts);
    char msg[512], line[650];
    va_list args; va_start(args,fmt); vsnprintf(msg,sizeof msg,fmt,args); va_end(args);
    snprintf(line,sizeof line,"%04d-%02d-%02d %02d:%02d:%02d.%03d %s\r\n",ts.wYear,ts.wMonth,ts.wDay,ts.wHour,ts.wMinute,ts.wSecond,ts.wMilliseconds,msg);
    HANDLE h=CreateFileW(file,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h!=INVALID_HANDLE_VALUE){
        DWORD bytes=0; WriteFile(h,line,DWORD(strlen(line)),&bytes,nullptr); CloseHandle(h);
    }
    SetLastError(saved);
}
inline void init(const wchar_t* path) {
    if(wcslen(path)>MAX_PATH-10) return;
    wcscpy_s(file,path);
    WIN32_FILE_ATTRIBUTE_DATA meta{};
    if(GetFileAttributesExW(file,GetFileExInfoStandard,&meta) && (meta.nFileSizeHigh||meta.nFileSizeLow>4*1024*1024)){
        wchar_t old[MAX_PATH]; swprintf_s(old,L"%s.prev",file); MoveFileExW(file,old,MOVEFILE_REPLACE_EXISTING);
    }
    write("SESSION diagnostics v2 pid=%lu | ACCEPTED = handler returned success, not gameplay verification",GetCurrentProcessId());
}
inline void command(const carlink::Command& c,const char* stage,const char* detail=""){
    write("[%s] id=%u %s index=%u value=%.9g %s %s",origin(c.id),c.id,name(c),c.index,double(c.value),stage,detail);
}
struct Record{carlink::Command cmd; const char* reason; bool active;};
inline Record pending[256]{};
inline Record* lookup(uint32_t id){
    for(auto& r:pending) if(r.active && r.cmd.id==id) return &r;
    return nullptr;
}
inline void received(const carlink::Command& c){
    command(c,"REQUEST");
    for(auto& r:pending) if(!r.active){r={c,nullptr,true};return;}
    write("id=%u diagnostic tracker full",c.id);
}
inline void why(uint32_t id,const char* reason){if(auto* r=lookup(id)) r->reason=reason;}
inline void answer(uint32_t id,carlink::Status result){
    if(auto* r=lookup(id)){
        if(result==carlink::DONE)command(r->cmd,"ACCEPTED");
        else if(result==carlink::INVALID)command(r->cmd,"INVALID","command or parameter outside protocol");
        else command(r->cmd,"REFUSED",r->reason?r->reason:"no precise reason returned by handler");
        r->active=false;
    }else write("id=%u untracked result=%u",id,unsigned(result));
}
}
