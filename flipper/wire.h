#ifndef AGII_WIRE_H
#define AGII_WIRE_H
#include <stdint.h>
#include <stddef.h>
// USB CDC interface 1, little endian. One packet per exchange.
enum {PK_READY=1,PK_INSIDE=2,PK_AIR=4,PK_CHEATS=8,PK_LIGHT=16,PK_HIGH=32,PK_LEFT=64,PK_RIGHT=128};
enum {PK_POLL=0,PK_PREV=33,PK_NEXT=34,PK_STAR=35,PK_TUNE=36,PK_POWER=37,PK_EXT=64,PK_LABEL=128,PK_STATIONS=40};
enum {PK_OK=1,PK_OFF,PK_CAR,PK_DENIED,PK_WAIT,PK_NO_RADIO};
#pragma pack(push,1)
typedef struct {
    uint8_t tag[3],seq,action,value,check;
} PocketRequest;
typedef struct {
    uint8_t tag[3],flags,seq,result;
    uint32_t toggles;
    int16_t speed;
    uint16_t altitude,heading;
    int8_t bank,pitch;
    uint8_t hour,minute,zone,weather,wind,stars;
    int8_t fuel,bond;
    uint8_t lead,hp;
    int32_t wallet;
    int8_t station;
    uint8_t stations;
    char radio[16],car[11];
    uint8_t check;
} PocketFrame;
#pragma pack(pop)
static inline uint8_t pocket_sum(const void* data,size_t n){
    const uint8_t* p=(const uint8_t*)data;
    uint8_t v=97;
    for(size_t i=0;i<n-1;i++)v=(uint8_t)(v*31+p[i]);
    return v;
}
static inline int pocket_valid(const void* data,size_t n){
    const uint8_t* p=(const uint8_t*)data;
    return p[0]=='A'&&p[1]=='G'&&p[2]==2&&p[n-1]==pocket_sum(data,n);
}


#endif
