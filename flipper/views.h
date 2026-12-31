#include "deck.h"
#pragma once
static void ink(Canvas* c,bool dark){canvas_set_color(c,dark?ColorBlack:ColorWhite);}
static void bar(Canvas* c,int y,int h,bool dark){
    ink(c,dark);canvas_draw_box(c,0,y,128,h);ink(c,!dark);
}
static void mid(Canvas* c,int y,const char* str){canvas_draw_str_aligned(c,64,y,AlignCenter,AlignBottom,str);}
static void right(Canvas* c,int y,const char* str){canvas_draw_str_aligned(c,126,y,AlignRight,AlignBottom,str);}
// A 4.8 s loop in the margins of the existing bond artwork. Keep the
// measured score and its image still, and let gain/loss clips take over.
static void loveIdle(Canvas* c,int phase){
    const uint8_t heart[]={54,127,127,62,28,8};
    const int drift[]={0,1,2,2,1,0,-1,-2,-2,-1,0,0};
    for(int i=0;i<4;i++){
        int a=(phase+12*i)%48;
        if(a>=36)continue;
        int x=(i&1?106:14)+(i<2?6:-6)+drift[(a/3)%12], y=44-a*8/10;
        ink(c,true);
        if(a<6||a>=30){
            canvas_draw_line(c,x+1,y+2,x+5,y+2);
            canvas_draw_line(c,x+3,y,x+3,y+4);
        }else{
            for(int j=0;j<6;j++)for(int b=0;b<7;b++)if(heart[j]&(1<<b))
                canvas_draw_box(c,x+b-1,y+j-1,3,3);
            ink(c,false);
            for(int j=0;j<6;j++)for(int b=0;b<7;b++)if(heart[j]&(1<<b))
                canvas_draw_dot(c,x+b,y+j);
        }
    }
    ink(c,true);
}
static void stars(Canvas* c,int x,int y,int count,int scale){
    const uint8_t shape[]={8,28,127,62,28,54,34};
    for(int i=0;i<6;i++)for(int j=0;j<7;j++)for(int k=0;k<7;k++){
        int bit=1<<k;
        if(!(shape[j]&bit))continue;
        if(i>=count&&j>0&&j<6&&(shape[j-1]&shape[j+1]&bit)&&(shape[j]&(bit<<1))&&(shape[j]&(bit>>1)))continue;
        canvas_draw_box(c,x+(i*10+k)*scale,y+j*scale,scale,scale);
    }
}
static void gauge(Canvas* c,int x,int y,int w,int val){
    canvas_draw_frame(c,x,y,w,6);
    if(val>0&&val<=100)canvas_draw_box(c,x+1,y+1,1+(w-3)*val/100,4);
}
static int wave(int deg){
    static const int q[]={0,9,17,26,34,42,50,57,64,71,77,82,87,91,94,97,98,100,100};
    int n=((deg+720)%360+2)/5;
    int k=n%36;
    return (n>=36&&n<72?-1:1)*q[k>18?36-k:k];
}
static void dashboard(Canvas* c,State* s,const char* time){
    PocketFrame* f=&s->f;
    bool day=sky(f)!=2;
    char b[32];
    int speed=abs(f->speed);
    bar(c,0,64,!day);
    if(f->stars)stars(c,3,2,f->stars,1);
    else canvas_draw_str(c,2,10,f->car);
    right(c,10,time);
    if(s->phase%8<4){
        if(f->flags&PK_LEFT)canvas_draw_str(c,66,10,"<<");
        if(f->flags&PK_RIGHT)canvas_draw_str(c,81,10,">>");
    }
    canvas_draw_line(c,0,12,127,12);
    for(int a=0;a<=180;a+=2){
        int x=-wave(a+90),y=-wave(a),r=a%30==0?18:a%10==0?21:24;
        canvas_draw_line(c,28+x*r/100,41+y*r/100,28+x*25/100,41+y*25/100);
    }
    int a=speed>=300?180:speed*180/300;
    canvas_draw_line(c,28,41,28-wave(a+90)*22/100,41-wave(a)*22/100);
    canvas_draw_disc(c,28,41,3);
    snprintf(b,sizeof b,"%d",speed);
    canvas_set_font(c,FontBigNumbers);
    canvas_draw_str_aligned(c,93,34,AlignCenter,AlignBottom,b);
    canvas_set_font(c,FontSecondary);
    canvas_draw_str(c,2,52,f->speed<0?"REV":f->flags&PK_HIGH?"HIGH":f->flags&PK_LIGHT?"LAMP":"0");
    canvas_draw_str(c,38,52,"300");
    right(c,45,"km/h");
    if(f->fuel>=0){gauge(c,61,39,35,f->fuel);snprintf(b,sizeof b,"Fuel %d%%",f->fuel);right(c,54,b);}
    bar(c,54,10,day);
    if(s->power==1)mid(c,63,"OK  /  RADIO ON");
    else {
        for(int j=0;j<4;j++){int h=2+(s->phase+j*3)%6;canvas_draw_box(c,2+j*3,63-h,2,h);}
        mid(c,63,f->radio);
        canvas_draw_str(c,114,63,"FM");
    }
}
static void flight(Canvas* c,PocketFrame* f){
    char b[32];
    snprintf(b,sizeof b,"HDG %03u",f->heading);
    bar(c,0,11,true);mid(c,10,b);canvas_draw_str(c,2,10,"AIR");right(c,10,"AGL");
    ink(c,true);
    int x=wave(90+f->bank),y=wave(f->bank);
    for(int j=-22;j<=22;j++)for(int i=-22;i<=22;i++){
        if(i*i+j*j>484)continue;
        if((j*x-i*y>f->pitch*24)&&((i+j)&1))canvas_draw_dot(c,64+i,37+j);
    }
    canvas_draw_circle(c,64,37,23);
    canvas_draw_line(c,49,37,60,37);canvas_draw_line(c,68,37,79,37);
    canvas_draw_disc(c,64,37,2);
    canvas_draw_str(c,2,28,"km/h");right(c,28,"meters");
    snprintf(b,sizeof b,"%d",abs(f->speed));canvas_draw_str(c,2,43,b);
    snprintf(b,sizeof b,"%u",f->altitude);right(c,43,b);
    snprintf(b,sizeof b,"B %d",f->bank);canvas_draw_str(c,2,60,b);
    snprintf(b,sizeof b,"P %d",f->pitch);right(c,60,b);
}
static void bevel(Canvas* c,int y,int w,int h,int slope){
    for(int j=0;j<h;j++)canvas_draw_line(c,0,y+j,w-j/slope,y+j);
}
static void badge(Canvas* c,int y,const char* title,const char* info){
    bar(c,y,12,true);
    canvas_draw_str(c,3,y+10,title);
    right(c,y+10,info);
    for(int i=0;i<3;i++){
        canvas_draw_line(c,67+i*4,y+8,70+i*4,y+3);
        canvas_draw_line(c,68+i*4,y+8,71+i*4,y+3);
    }
}
static void fitText(Canvas* c,int x,int y,const char* text,int limit,int phase){
    int w=canvas_string_width(c,text);
    if(w<=limit){canvas_draw_str(c,x,y,text);return;}
    int delta=w-limit,step=(phase*2)%(delta*2+36);
    int offset=step<18?0:step<delta+18?step-18:step<delta+36?delta:2*delta+36-step;
    canvas_draw_str(c,x-offset,y,text);
}
static void cheats(Canvas* c,State* s){
    canvas_draw_xbm(c,0,0,128,14,decks[s->tab]);
    for(int i=0;i<4;i++){
        int row=s->row/4*4+i,id=s->tab*8+row,y=15+i*12;
        bool sel=row==s->row;
        bool on=(s->f.toggles&(1u<<id))!=0;
        ink(c,true);
        if(sel){
            bevel(c,y,122,12,3);
            ink(c,false);
            for(int k=0;k<2;k++){
                canvas_draw_line(c,3+k,y+3,6+k,y+6);
                canvas_draw_line(c,6+k,y+6,3+k,y+9);
            }
        }else canvas_draw_box(c,4,y+5,2,2);
        canvas_draw_str(c,11,y+10,actions[id]);
        if(id==7||id==10||id==14||id==15||id==19||id==30){
            for(int j=0;j<2;j++)for(int k=0;k<4;k++)canvas_draw_box(c,102+5*j+k,y+2+k,2,8-2*k);
        }else{
            int x=98;
            canvas_draw_rframe(c,x,y+1,18,10,5);
            if(on){
                canvas_draw_rbox(c,x,y+1,18,10,5);ink(c,sel);
                canvas_draw_disc(c,x+13,y+6,3);
                canvas_draw_line(c,x+4,y+4,x+4,y+7);
            }else canvas_draw_disc(c,x+5,y+6,3);
        }
    }
    ink(c,true);
    for(int j=0;j<8;j++)canvas_draw_box(c,125,16+j*6,2,3);
    canvas_draw_box(c,124,15+6*s->row,4,5);
}
static void stationList(Canvas* c,State* s){
    const int count=s->f.stations;
    if(!count)return;
    char num[28],fallback[20];
    snprintf(num,sizeof num,"%02d / %02d",s->cursor+1,count);
    badge(c,0,"STATIONS",num);
    for(int k=-1;k<=1;k++){
        if((count==1&&k)||(count==2&&k<0))continue;
        int i=(count+s->cursor+k)%count,y=27+13*k;
        bool active=i==s->f.station;
        bar(c,y,13,k==0);
        snprintf(fallback,sizeof fallback,"Station %02d",i+1);
        fitText(c,15,y+11,s->stationNames[i][0]?s->stationNames[i]:fallback,109,k==0?s->phase:0);
        ink(c,k==0);canvas_draw_box(c,0,y,14,13);ink(c,k!=0);
        if(active){
            for(int j=0;j<3;j++){
                int h=3+(s->phase+2*j)%6;
                canvas_draw_box(c,3+3*j,y+10-h,2,h);
            }
        }else canvas_draw_frame(c,5,y+5,4,4);
    }
    bar(c,54,10,true);mid(c,63,"OK tune    Back cancel");
}
static void radioView(Canvas* c,State* s,const char* time){
    PocketFrame* f=&s->f;
    char number[20];
    if(!(f->flags&PK_INSIDE)){bar(c,0,64,false);mid(c,30,"Enter a vehicle");mid(c,46,"Back for channels");return;}
    if(s->picker){bar(c,0,64,false);stationList(c,s);return;}
    badge(c,0,s->power==1?"FM  /  OFF":s->power==2?"FM  /  ON":"FM  /  ?",time);
    ink(c,false);canvas_draw_box(c,76,13,52,39);
    ink(c,true);
    if(s->power==1){
        canvas_draw_circle(c,100,26,9);ink(c,false);canvas_draw_box(c,96,15,9,8);ink(c,true);
        canvas_draw_box(c,99,14,3,13);
        canvas_draw_str_aligned(c,101,47,AlignCenter,AlignBottom,"STANDBY");
        bar(c,52,12,true);mid(c,62,"OK   /   POWER ON");return;
    }
    for(int j=0;j<9;j++){
        int h=f->station<0?1:1+abs(wave(s->phase*19+j*39)+wave(s->phase*13+j*31))/25;
        for(int i=0;i<h;i++)canvas_draw_box(c,80+5*j,33-i*2,4,1);
    }
    snprintf(number,sizeof number,"%02d / %02d",f->station+1,f->stations);
    canvas_draw_str_aligned(c,102,45,AlignCenter,AlignBottom,number);
    bar(c,51,13,true);mid(c,62,f->station<0?"OK  /  STATIONS":f->radio);
    canvas_draw_str(c,2,62,"<");right(c,62,">");
}
static void view(Canvas* c,State* s){
    canvas_clear(c);ink(c,true);canvas_set_font(c,FontSecondary);
    PocketFrame* f=&s->f;
    char time[16],b[52];
    snprintf(time,sizeof time,"%02u:%02u",f->hour,f->minute);
    if(s->error||!s->usb){
        mid(c,21,s->error?"Artwork unavailable":"USB busy");
        mid(c,36,s->error?"Reinstall FAP on SD":"Close qFlipper");
        mid(c,52,"Back to exit");return;
    }
    if(s->scene>=0)canvas_draw_xbm(c,0,0,128,64,s->bitmap);
    if(s->menu&&!s->age)return;
    if(!(f->flags&PK_READY)){
        bar(c,50,14,true);mid(c,61,s->paired?"Waiting for story mode":"USB  /  Start ViceLink");return;
    }
    int page=displayed(s);
    if(((page==Drive||page==Road)&&!(f->flags&PK_INSIDE))||(page==Flight&&!(f->flags&PK_AIR))){
        bar(c,0,64,false);mid(c,32,page==Flight?"Board an aircraft":"Enter a vehicle");mid(c,50,"OK for channels");
    }else switch(page){
    case City:case Weather:
        badge(c,0,page==City?areas[f->zone]:"WEATHER",time);
        bar(c,52,12,true);canvas_draw_str(c,2,62,weatherName(f));
        snprintf(b,sizeof b,"%u km/h",f->wind);right(c,62,b);break;
    case Drive:dashboard(c,s,time);break;
    case Road:
        bar(c,0,11,true);canvas_draw_str(c,1,10,time);
        snprintf(b,sizeof b,"%d",f->speed);right(c,10,b);
        if(f->stars)stars(c,38,2,f->stars,1);
        else mid(c,10,"km/h");
        break;
    case Flight:flight(c,f);break;
    case Radio:radioView(c,s,time);break;
    case Wanted:
        if(!s->wanted&&s->page==Wanted){
            bar(c,0,19,false);snprintf(b,sizeof b,"Set %d   /   OK apply",s->stars);mid(c,14,b);
        }
        ink(c,true);stars(c,7,47,f->stars,2);break;
    case Player:
        bar(c,0,13,true);canvas_draw_str(c,2,11,f->lead==1?"JASON":f->lead==2?"LUCIA":"PLAYER");right(c,11,time);
        ink(c,true);canvas_draw_str(c,2,26,areas[f->zone]);right(c,26,f->flags&PK_INSIDE?"Riding":"On foot");
        canvas_draw_str(c,2,40,"HP");if(f->hp<=100)gauge(c,19,33,44,f->hp);
        if(f->wallet>=0){snprintf(b,sizeof b,"$%ld",(long)f->wallet);right(c,40,b);}
        stars(c,3,51,f->stars,1);
        if(f->bond>=0){snprintf(b,sizeof b,"Bond %d%%",f->bond);right(c,59,b);}
        break;
    case Heart:
        if(s->age>=48&&s->to==100)break;
        if(!s->age)loveIdle(c,s->phase);
        bar(c,0,11,true);
        if(s->age)snprintf(b,sizeof b,"BOND %+d",s->to-s->from);
        else snprintf(b,sizeof b,"LOVE METER");
        canvas_draw_str(c,2,10,b);right(c,10,time);
        bar(c,52,12,true);
        if(score(s)<0)mid(c,62,"Bond unavailable");
        else {gauge(c,4,55,86,score(s));snprintf(b,sizeof b,"%d%%",score(s));right(c,62,b);}
        break;
    case Cheats:cheats(c,s);break;
    }
    if(s->notice&&!s->age){
        bar(c,48,16,false);
        ink(c,true);bevel(c,49,127,15,3);
        ink(c,false);mid(c,60,s->message);
    }
}

