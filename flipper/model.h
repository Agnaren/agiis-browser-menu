#pragma once
#include "wire.h"
#include "clips.h"
enum {Auto,City,Weather,Drive,Road,Flight,Radio,Wanted,Player,Heart,Cheats,Pages};
static const char* const actions[]={
 "God mode","Infinite ammo","Infinite stamina","Infinite focus","Never wanted","Run 3x","Invisible","Heal",
 "Endless fuel","Auto repair","Boost","Vehicle god","Flying car","Power 5x","Repair","Flip upright",
 "Slow motion","Moon gravity","Storm","Midnight","Freeze clock","Sunshine","Hurricane","Gale",
 "Super jump","Force field","Quake","Riot","Meteors","Fire ammo","Spawn guard","Tornado"};
static const char* const areas[]={"Vice City","Ocean Beach","Grassrivers","Airport","Port Gellhorn","Key Lento"};
static const char* const conditions[]={"Sunset","Sunny","Night","Storm","Fog","Hurricane","Dawn","Cloudy"};
typedef struct {
    PocketFrame f;
    bool picker,tuning;
    int cursor,target,power;
    char stationNames[PK_STATIONS][25];
    char status[36];
    int page,selection,tab,row,stars,prior,from,to,age,pendingBond,wanted;
    int scene,phase,road,miss,notice,wait;
    uint8_t serial,ack,action,value;
    bool menu,usb,error,paired;
    const char* message;
    uint8_t bitmap[1024];
} State;
static void note(State* s,const char* msg){s->message=msg;s->notice=15;}
static int sky(const PocketFrame* f){
    if(f->weather>=7)return 3;
    if(f->hour<6||f->hour>=20)return 2;
    return f->hour>=18||f->hour<7?1:0;
}
static int climate(const PocketFrame* f){
    if(f->weather>=10)return 5;
    if(f->weather>=7)return 3;
    if(f->weather>=5)return 4;
    if(f->hour==5||f->hour==6)return 6;
    if(sky(f)==2)return 2;
    if(sky(f)==1)return 0;
    return f->weather==4?7:1;
}
static const char* weatherName(const PocketFrame* f){
    if(f->weather==7)return "Rain";
    if(f->weather==10)return "Tropical storm";
    return conditions[climate(f)];
}
static int displayed(const State* s){
    if(s->age)return Heart;
    if(s->wanted)return Wanted;
    if(s->page!=Auto)return s->page;
    if(s->f.flags&PK_AIR)return Flight;
    if(s->f.flags&PK_INSIDE)return Drive;
    return (s->phase/65)%2?Weather:City;
}
static int score(const State* s){
    if(!s->age)return s->f.bond;
    if(s->age<=5)return s->from;
    if(s->age>=21)return s->to;
    return s->from+(s->to-s->from)*(s->age-5)/16;
}
static int imageFor(State* s){
    if(s->menu&&!s->age)return clips[41].first+s->selection;
    int k=0,n=s->phase;
    if(s->f.flags&PK_READY){
        switch(displayed(s)){
        case City:k=13+4*s->f.zone+sky(&s->f);break;
        case Weather:k=1+climate(&s->f);break;
        case Road:k=9+(sky(&s->f)==2);n=s->road/80;break;
        case Radio:k=11;if(s->f.station<0||s->power==1)n=0;break;
        case Wanted:k=12;break;
        case Heart:
            if(s->age>=48&&s->to==100){k=40;n=s->age-48;}
            else if(s->age>=24&&s->to>=94&&s->to>s->from){k=39;n=s->age-24;}
            else {k=(s->age&&s->from>s->to)?38:37;n=score(s);if(n<0)n=0;}
            break;
        default:return -1;
        }
    }
    return clips[k].first+n%clips[k].count;
}
static void event(State* s,int a,int b){
    s->from=a;s->to=b;s->age=1;s->pendingBond=-1;
}
static void receive(State* s,PocketFrame f){
    if(f.zone>=6||f.stars>6||f.bond>100||f.bond< -1||f.hour>23||f.minute>59)return;
    int power=f.stations>>6;f.stations&=63;
    if(f.stations>PK_STATIONS || f.station>=PK_STATIONS)return;
    s->power=power;
    if(f.stations!=s->f.stations || !(f.flags&PK_INSIDE)){
        memset(s->stationNames,0,sizeof(s->stationNames));
        s->picker=false;
    }
    if(f.car[0]==1 && (unsigned char)f.car[1]<f.stations){
        char* name=s->stationNames[(unsigned char)f.car[1]];
        memcpy(name,f.radio,16);memcpy(name+16,f.car+2,8);name[24]=0;
        memcpy(f.car,s->f.car,sizeof(f.car));memcpy(f.radio,s->f.radio,sizeof(f.radio));
    }
    f.car[10]=0;f.radio[15]=0;
    s->miss=0;s->paired=true;
    if(s->wait && f.seq==s->serial && !f.result){
        // ViceLink has it and the game is still busy with it, a spawn for example.
        if(s->wait<15)s->wait=15;
        if(!s->notice)note(s,"Working...");
    }
    if(s->wait && f.seq==s->serial && f.result){
        if(s->tuning && f.result==PK_OK && (f.flags&PK_INSIDE)){
            if(s->target<0 && power==2){
                s->tuning=false;s->wait=0;note(s,"Radio on");
            }else if(s->target>=0 && f.station==s->target && power!=1){
                s->tuning=false;s->wait=0;
                snprintf(s->status,sizeof s->status,"%02d  %.15s",f.station+1,f.radio);
                note(s,s->status);
            }
        }else{
        s->wait=0;s->tuning=false;
        const char* labels[]={"","Accepted","Use cheats is off","Enter a vehicle","Refused","Check game","No stations"};
        note(s,f.result<=PK_NO_RADIO?labels[f.result]:"No reply");
        }
    }
    s->ack=f.seq;
    if(!(f.flags&PK_READY)){
        s->prior=-1;s->wanted=s->age=0;
    }else{
        if(f.bond>=0 && s->prior>=0 && f.bond!=s->prior){
            if(s->age)s->pendingBond=f.bond;
            else event(s,s->prior,f.bond);
        }
        s->prior=f.bond;
        if((s->f.flags&PK_READY)&&f.stars>s->f.stars&&!s->menu&&s->page!=Cheats&&s->page!=Wanted)s->wanted=22;
        if(!f.stars)s->wanted=0;
        if(s->page!=Wanted)s->stars=f.stars;
    }
    s->f=f;
}
static void tick(State* s){
    s->phase=(s->phase+1)%104000;
    if(s->notice)s->notice--;
    if(s->wait&&!--s->wait){note(s,s->tuning?(s->power==1?"Radio still off":"Tune unconfirmed"):"No confirmation");s->tuning=false;}
    if(s->age){
        if(++s->age>=(s->to==100?85:46)){
            s->age=0;
            if(s->pendingBond>=0&&s->pendingBond!=s->to)event(s,s->to,s->pendingBond);
        }
    }else if(s->wanted)s->wanted--;
    if(s->miss<100)s->miss++;
    if(s->miss>=18){s->power=0;s->paired=s->tuning=s->picker=false;s->f.flags=0;s->prior=-1;s->age=s->wanted=s->wait=s->action=0;}
    if(s->f.flags&PK_INSIDE)s->road=(s->road+3840+s->f.speed)%3840;
}
static void request(State* s,int act,int value){
    if(s->wait||s->action)return;
    if(!(s->f.flags&PK_READY)||s->miss>5){note(s,"Game not ready");return;}
    if(act!=PK_POWER&&act!=PK_PREV&&act!=PK_NEXT&&act!=PK_TUNE&&!(s->f.flags&PK_CHEATS)){note(s,"Use cheats is off");return;}
    do{s->serial++;}while(!s->serial||s->serial==s->ack);
    s->action=act;s->value=value;s->wait=15;
    note(s,"Sending...");
}
static uint8_t lookupLabel(State* s){
    if(!s->picker || s->wait || !s->f.stations)return 0;
    int n=s->f.stations;
    for(int i=0;i<n;i++){
        int slot=(s->cursor+(i%2?-1:1)*((i+1)/2)+n)%n;
        if(!s->stationNames[slot][0])return PK_LABEL+slot;
    }
    return 0;
}
static bool radioReady(State* s){
    if(!(s->f.flags&PK_READY)||s->miss>5){note(s,"Game not ready");return false;}
    if(!(s->f.flags&PK_INSIDE)){note(s,"Enter a vehicle");return false;}
    if(!s->f.stations){note(s,"No stations");return false;}
    return true;
}
static void tune(State* s,int step){
    if(!radioReady(s)||s->wait)return;
    int n=s->f.stations;
    s->target=step==0?s->cursor:s->f.station<0?(step>0?0:n-1):(s->f.station+step+n)%n;
    s->picker=false;s->tuning=true;
    request(s,step==0?PK_TUNE:step>0?PK_NEXT:PK_PREV,s->target);
    s->wait=24;note(s,"Tuning...");
}
static bool handle(State* s,InputEvent e){
    InputKey k=e.key;
    if(k==InputKeyBack&&e.type==InputTypeLong)return false;
    if(s->error||!s->usb)return k!=InputKeyBack;
    if(s->age)return true;
    if(s->wanted){s->wanted=0;return true;}
    if(k==InputKeyBack){
        if(s->picker)s->picker=false;
        else if(s->menu)s->menu=false;
        else if(!s->page)return false;
        else {s->menu=true;s->selection=s->page;}
        return true;
    }
    int d=(k==InputKeyLeft||k==InputKeyUp)?-1:1;
    if(e.type==InputTypeLong){
        if(k==InputKeyOk){s->page=Cheats;s->menu=s->picker=false;}
        else if(k==InputKeyLeft||k==InputKeyRight){s->menu=true;s->picker=false;s->selection=s->page;}
        else if(!s->menu&&!s->picker&&(k==InputKeyUp||k==InputKeyDown))tune(s,k==InputKeyUp?1:-1);
        return true;
    }
    if(!s->picker&&!s->menu&&k==InputKeyOk&&(s->f.flags&PK_INSIDE)&&
       (s->power==1 || (!s->power&&s->page==Radio)) &&
       (s->page==Radio||displayed(s)==Drive||s->page==Road||s->page==Flight)){
        if(!s->wait&&s->miss<=5&&(s->f.flags&PK_READY)){
            s->target=-1;s->tuning=true;request(s,PK_POWER,0);s->wait=24;note(s,"Radio starting");
        }
        return true;
    }
    if(s->picker){
        if(k==InputKeyOk)tune(s,0);
        else if(s->f.stations)s->cursor=(s->cursor+d+s->f.stations)%s->f.stations;
    }else if(s->menu){
        if(k==InputKeyOk){s->page=s->selection;s->menu=false;s->stars=s->f.stars;}
        else s->selection=(s->selection+d+Pages)%Pages;
    }else if(s->page==Cheats){
        if(k==InputKeyOk){
            int id=s->tab*8+s->row;
            request(s,id+1,!(s->f.toggles&(1u<<id)));
        }else if(k==InputKeyLeft||k==InputKeyRight){s->tab=(s->tab+d+4)%4;s->row=0;}
        else s->row=(s->row+d+8)%8;
    }else if(s->page==Radio){
        if(k==InputKeyOk){
            if(radioReady(s)&&!s->wait){
                s->picker=true;s->cursor=s->f.station<0?0:s->f.station;s->notice=0;
                memset(s->stationNames,0,sizeof s->stationNames);
            }
        }else tune(s,(k==InputKeyRight||k==InputKeyUp)?1:-1);
    }else if(k==InputKeyOk&&s->page==Wanted){
        request(s,PK_STAR,s->stars);
    }else if(k==InputKeyOk){
        s->menu=true;s->selection=s->page;
    }else if(k==InputKeyLeft||k==InputKeyRight){
        s->page=(s->page+d+Pages)%Pages;s->stars=s->f.stars;
    }else if(s->page==Wanted)s->stars=(s->stars-d+7)%7;
    else if(displayed(s)==Drive||displayed(s)==Road||displayed(s)==Flight)tune(s,d<0?1:-1);
    else {s->menu=true;s->selection=(s->page+d+Pages)%Pages;}
    return true;
}
