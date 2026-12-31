// The Flipper app's own logic (flipper/model.h) for pocket_test.cpp, with stand-ins for the few firmware types it uses.
#pragma warning(disable: 4244 4505 4100 4996)  // the firmware compiler is less strict about these
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef enum {InputKeyUp,InputKeyDown,InputKeyRight,InputKeyLeft,InputKeyOk,InputKeyBack} InputKey;
typedef enum {InputTypeShort,InputTypeLong} InputType;
typedef struct {InputKey key; InputType type;} InputEvent;
#include "../flipper/model.h"
static State s;
void flipStart(void){memset(&s,0,sizeof s);s.prior=-1;s.scene=-1;s.pendingBond=-1;s.usb=true;}
void flipReceive(const PocketFrame* f){receive(&s,*f);}
void flipTick(PocketRequest* r){  // tick(), then the request exchange() in live.c sends
    tick(&s);
    if(!s.wait||s.miss>5)s.action=0;
    PocketRequest q={{'A','G',2},s.serial,s.action,s.action?s.value:PK_EXT,0};
    q.check=pocket_sum(&q,sizeof q);
    s.action=0;*r=q;
}
void flipPress(int action,int value){request(&s,action,value);}
const char* flipMessage(void){return s.message?s.message:"";}
int flipPaired(void){return s.paired;}
int flipWaiting(void){return s.wait>0;}
