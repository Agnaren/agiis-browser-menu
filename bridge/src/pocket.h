#pragma once
#include <setupapi.h>
#include <atomic>
#include <memory>
#include <thread>
#include "../../shared/pocket.h"
namespace pocket {
using namespace carlink;
inline std::atomic<int> connected{0};
static_assert(sizeof(PocketFrame)==62 && sizeof(PocketRequest)==7);
struct Choice{uint32_t op,index;int on,off;};
constexpr Choice choices[]={
 {OP_DO,F_GOD,1,0},{OP_DO,F_AMMO,1,0},{OP_DO,F_STAMINA,1,0},{OP_DO,F_FOCUS,1,0},
 {OP_DO,F_NEVER_WANTED,1,0},{OP_DO,F_RUN,300,100},{OP_DO,F_UNSEEN,1,0},{OP_DO,A_HEAL,0,0},
 {OP_DO,F_FUEL,1,0},{OP_AUTO_REPAIR,0,1,0},{OP_BOOST,0,0,0},{OP_GOD,0,1,0},
 {OP_DO,F_CAR_FLY,1,0},{OP_POWER,0,5,1},{OP_REPAIR,0,0,0},{OP_FLIP,0,0,0},
 {OP_DO,F_SPEED,35,100},{OP_DO,F_GRAVITY,2,0},{OP_DO,F_WEATHER,8,0},{OP_DO,A_HOUR,0,0},
 {OP_DO,F_CLOCK,1,0},{OP_DO,F_WEATHER,1,0},{OP_DO,F_WEATHER,11,0},{OP_DO,F_WIND,5,0},
 {OP_DO,F_JUMP,1,0},{OP_DO,F_FIELD,10,0},{OP_DO,F_QUAKE,5,0},{OP_DO,F_RIOT,1,0},
 {OP_DO,F_METEORS,1,0},{OP_DO,F_GUN,6,0},{OP_DO,A_GUARD,0,0},{OP_DO,F_TORNADO,1,0}
};
static_assert(std::size(choices)==32);
uint32_t toggles(const State& s){
    uint32_t v=0;
    for(unsigned i=0;i<32;i++){
        const auto c=choices[i];
        if(c.on==c.off)continue;
        int value=c.op==OP_DO?s.fx[c.index]:int(c.op==OP_POWER?s.power:c.op==OP_AUTO_REPAIR?s.autoRepair:s.god);
        if(value==c.on)v|=1u<<i;
    }
    return v;
}
template<class G> uint8_t act(G& game,const State& s,const PocketRequest& r){
    uint32_t op=OP_DO,index=0;
    int value=0;
    if(r.action==PK_POWER){
        if(!s.inside)return PK_CAR;
        op=OP_RADIO;index=RADIO_ON;
    }else if(r.action==PK_PREV||r.action==PK_NEXT||r.action==PK_TUNE){
        if(!s.inside)return PK_CAR;
        if(!s.stationCount||s.stationCount>MAX_STATIONS)return PK_NO_RADIO;
        int n=int(s.stationCount);
        op=OP_RADIO;index=RADIO_TUNE;
        if(r.action==PK_TUNE){
            if(r.value>=n)return PK_DENIED;
            value=r.value;
        }else value=s.radio<0?(r.action==PK_NEXT?0:n-1):(s.radio+(r.action==PK_NEXT?1:-1)+n)%n;
    }else{
        if(!s.cheats)return PK_OFF;
        if(r.action==PK_STAR && r.value<=6){index=A_STARS;value=r.value;}
        else if(r.action>=1 && r.action<=32 && r.value<=1){
            if(r.action>=9&&r.action<=16&&!s.inside)return PK_CAR;
            auto c=choices[r.action-1];op=c.op;index=c.index;value=r.value?c.on:c.off;
        }else return PK_DENIED;
    }
    if(!game.running())return PK_WAIT;
    menu_trace::write("[Flipper] USB seq=%u action=%u target=%d",unsigned(r.seq),unsigned(r.action),value);
    auto result=game.send(op,index,float(value),true);
    return uint8_t(result==Game::DONE?PK_OK:result==Game::REFUSED||result==Game::INVALID?PK_DENIED:PK_WAIT);
}
inline void blocked(const PocketRequest& r,uint8_t result){
    const char* reason=result==PK_OFF?"Use cheats is off":result==PK_CAR?"enter a vehicle first":
        result==PK_NO_RADIO?"no stations":result==PK_WAIT?"game busy or offline":"action refused";
    menu_trace::write("[Flipper] BLOCKED seq=%u action=%u %s",unsigned(r.seq),unsigned(r.action),reason);
}
template<size_t N>void label(char (&out)[N],const std::string& name){
    size_t i=0;
    for(unsigned char c:name)if(i+1<N && c>=32 && c<127)out[i++]=char(c);
    out[i]=0;
}
PocketFrame frame(const State& s,const std::string& car,const std::string& radio){
    PocketFrame f{};
    f.flags=PK_READY|(s.inside?PK_INSIDE:0)|(s.cheats?PK_CHEATS:0)|
        (s.inside&&(s.kind==KIND_PLANE||s.kind==KIND_HELI)?PK_AIR:0)|
        (s.lights?PK_LIGHT:0)|(s.highbeam?PK_HIGH:0)|((s.signal&3)<<6);
    f.speed=int16_t(std::lround(std::clamp(s.speed,-999.f,999.f)));
    f.altitude=uint16_t(std::clamp(s.height,0.f,65535.f));
    f.heading=uint16_t(s.heading);f.pitch=int8_t(s.pitch);f.bank=int8_t(s.bank);
    f.hour=uint8_t(s.hour);f.minute=uint8_t(s.minute);f.wind=uint8_t(s.wind);
    f.weather=uint8_t(s.weather & 255);f.zone=uint8_t(s.zone);f.hp=uint8_t(s.hp);
    f.stars=uint8_t(std::min(s.wanted,6u));f.fuel=int8_t(s.fuel);f.lead=uint8_t(s.lead);
    f.bond=int8_t(s.bond);f.wallet=s.money[0];f.toggles=toggles(s);
    f.station=s.inside?int8_t(s.radio):-1;f.stations=uint8_t(s.stationCount);
    label(f.radio,s.inside&&!radio.empty()?radio:"Radio off");label(f.car,car);
    return f;
}
// Poll with value 128 + slot requests one station label. All other telemetry
// stays live. Use the two text fields for 24 printable bytes in this response.
inline void directory(PocketFrame& f,uint8_t slot,const std::string& station){
    char text[25]{};
    label(text,station);
    f.car[0]=1;f.car[1]=char(slot);
    memcpy(f.radio,text,16);
    memcpy(f.car+2,text+16,9);
}
// The Flipper's dual CDC exposes the app on interface 2. Leave the first (CLI) port alone.
std::vector<int> ports(){
    std::vector<int> out;
    const GUID portsClass={0x4d36e978,0xe325,0x11ce,{0xbf,0xc1,0x08,0,0x2b,0xe1,0x03,0x18}};
    auto dev=SetupDiGetClassDevsW(&portsClass,nullptr,nullptr,DIGCF_PRESENT);
    if(dev==INVALID_HANDLE_VALUE)return out;
    SP_DEVINFO_DATA data{};data.cbSize=sizeof(data);
    for(DWORD i=0;SetupDiEnumDeviceInfo(dev,i,&data);++i){
        wchar_t id[400]{};
        constexpr wchar_t prefix[]=L"USB\\VID_0483&PID_5740&MI_02\\";
        if(!SetupDiGetDeviceInstanceIdW(dev,&data,id,400,nullptr)||_wcsnicmp(id,prefix,std::size(prefix)-1))continue;
        HKEY key=SetupDiOpenDevRegKey(dev,&data,DICS_FLAG_GLOBAL,0,DIREG_DEV,KEY_READ);
        if(key==INVALID_HANDLE_VALUE)continue;
        wchar_t name[32]{};DWORD len=sizeof(name);
        if(RegGetValueW(key,nullptr,L"PortName",RRF_RT_REG_SZ,nullptr,name,&len)==ERROR_SUCCESS&&!_wcsnicmp(name,L"COM",3))out.push_back(_wtoi(name+3));
        RegCloseKey(key);
    }
    SetupDiDestroyDeviceInfoList(dev);
    return out;
}
// Answers the Flipper until it goes quiet. An action runs beside this loop: a spawn can take seconds, and the
// Flipper takes 1.8 s of silence for a lost connection. Until the action is done its answer is result 0.
template<class G> void talk(G& game,HANDLE h,int port){
    PocketRequest req{};uint8_t last=0,result=0,jobSeq=0;
    std::shared_ptr<std::atomic<uint8_t>> job; // null: no action is running
    uint64_t seen=GetTickCount64();bool ready=false,extended=false;
    while(GetTickCount64()-seen<2200){
        uint8_t buf[64];DWORD n=0;
        if(!ReadFile(h,buf,sizeof(buf),&n,nullptr)){
            if(ready)menu_trace::write("[Flipper] ERROR USB read COM%d code=%lu",port,GetLastError());
            break;
        }
        for(DWORD i=0;i<n;i++){
            auto p=reinterpret_cast<uint8_t*>(&req);
            memmove(p,p+1,sizeof(req)-1);p[sizeof(req)-1]=buf[i];
            if(!pocket_valid(p,sizeof(req)))continue;
            if(!ready){
                if(req.action)continue;
                menu_trace::write("[Flipper] USB connected COM%d",port);ready=true;connected.store(port);
            }
            seen=GetTickCount64();
            if(!req.action && req.value==PK_EXT)extended=true;
            State s{};std::string model,radio;
            bool live=game.pocket(s,model,radio);
            if(const uint8_t done=job?job->load():uint8_t(0)){
                if(jobSeq==last)result=done;
                job.reset();
            }
            if(req.action && req.seq && req.seq!=last){
                last=req.seq;
                if(!live||job){result=PK_WAIT;blocked(req,result);} // one at a time
                else{
                    result=0;jobSeq=last;job=std::make_shared<std::atomic<uint8_t>>(uint8_t(0));
                    std::thread([&game,s,req,job]{
                        const uint8_t r=act(game,s,req);
                        if(r!=PK_OK)blocked(req,r);
                        job->store(r);
                    }).detach();
                }
            }
            PocketFrame f=live?frame(s,model,radio):PocketFrame{};
            if(live && !req.action && req.value>=PK_LABEL && req.value-PK_LABEL<int(s.stationCount)){
                auto slot=uint8_t(req.value-PK_LABEL);
                directory(f,slot,game.pocketStation(s,slot));
            }
            if(live && extended && s.inside && int32_t(s.car)==s.radioVehicle)
                f.stations|=uint8_t((s.radioPower&3)<<6);
            f.tag[0]='A';f.tag[1]='G';f.tag[2]=2;f.seq=last;f.result=result;f.check=pocket_sum(&f,sizeof(f));
            DWORD count=0;
            if(!WriteFile(h,&f,sizeof(f),&count,nullptr)||count!=sizeof(f)){
                menu_trace::write("[Flipper] ERROR USB write COM%d bytes=%lu",port,count);
                return;
            }
            req={};
        }
    }
    if(ready)menu_trace::write("[Flipper] USB disconnected COM%d",port);
}
void session(Game& game,HANDLE h,int port){
    DCB d{};d.DCBlength=sizeof(d);
    if(!GetCommState(h,&d))return;
    d.BaudRate=115200;d.ByteSize=8;d.Parity=NOPARITY;d.StopBits=ONESTOPBIT;
    d.fBinary=1;d.fParity=0;d.fDtrControl=DTR_CONTROL_ENABLE;d.fRtsControl=RTS_CONTROL_ENABLE;
    d.fOutxCtsFlow=d.fOutxDsrFlow=d.fDsrSensitivity=d.fOutX=d.fInX=d.fNull=d.fAbortOnError=0;
    COMMTIMEOUTS timeouts{15,0,120,0,250};
    if(!SetCommTimeouts(h,&timeouts)||!SetCommState(h,&d))return;
    talk(game,h,port);
}
void worker(Game* g,int overridePort){
    for(;;Sleep(950)){
        for(int port:ports()){
            if(port<1 || (overridePort && port!=overridePort))continue;
            auto path=L"\\\\.\\COM"+std::to_wstring(port);
            HANDLE h=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr);
            if(h==INVALID_HANDLE_VALUE)continue;
            session(*g,h,port);connected.store(0);
            CloseHandle(h);
        }
    }
}
}

