#include <furi.h>
#include <gui/gui.h>
#include <notification/notification_messages.h>
#include <storage/storage.h>
#include <furi_hal_usb.h>
#include <furi_hal_usb_cdc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "model.h"
#include "views.h"
#include "brand.h"
_Static_assert(sizeof(PocketFrame)==62,"wire format");
typedef struct {
    State s;
    uint8_t intro;
    FuriMessageQueue* keys;
    FuriMutex* mutex;
    volatile bool tx,rx;
    PocketRequest req;
    PocketFrame wire;
    uint8_t image[1024];
} App;
static void input(InputEvent* e,void* ctx){
    App* a=ctx;
    if(e->type==InputTypeShort||e->type==InputTypeLong)furi_message_queue_put(a->keys,e,0);
}
static void draw(Canvas* c,void* ctx){
    App* a=ctx;
    furi_mutex_acquire(a->mutex,FuriWaitForever);
    if(a->intro<15 && a->s.usb && !a->s.error && !a->s.age)viceIntro(c,a->intro);
    else view(c,&a->s);
    furi_mutex_release(a->mutex);
}
static void tx_done(void* ctx){((App*)ctx)->tx=true;}
static void rx_ready(void* ctx){((App*)ctx)->rx=true;}
static void line(void* ctx,CdcCtrlLine state){if(state&CdcCtrlLineDTR)tx_done(ctx);}
static void connection(void* ctx,CdcState state){if(state==CdcStateConnected)tx_done(ctx);}
static CdcCallbacks callbacks={.tx_ep_callback=tx_done,.rx_ep_callback=rx_ready,.ctrl_line_callback=line,.state_callback=connection};
static void exchange(App* a){
    State* s=&a->s;
    uint8_t buf[64];
    for(int pass=0;pass<4&&a->rx;pass++){
        a->rx=false;
        int n=furi_hal_cdc_receive(1,buf,sizeof buf);
        uint8_t* p=(uint8_t*)&a->wire;
        for(int i=0;i<n;i++){
            memmove(p,p+1,sizeof(a->wire)-1);
            p[sizeof(a->wire)-1]=buf[i];
            if(pocket_valid(p,sizeof(a->wire))){
                receive(s,a->wire);
                memset(p,0,sizeof(a->wire));
            }
        }
    }
    if(!(furi_hal_cdc_get_ctrl_line_state(1)&CdcCtrlLineDTR)){
        s->action=0;s->wait=0;return;
    }
    if(!a->tx&&s->miss<15)return;
    if(!s->wait||s->miss>5)s->action=0;
    a->req=(PocketRequest){{'A','G',2},s->serial,s->action,s->action?s->value:(s->picker?lookupLabel(s):PK_EXT),0};
    a->req.check=pocket_sum(&a->req,sizeof a->req);
    a->tx=false;
    furi_hal_cdc_send(1,(uint8_t*)&a->req,sizeof a->req);
    s->action=0;
}
int32_t agii_live_app(void* arg){
    UNUSED(arg);
    App* a=malloc(sizeof(App));memset(a,0,sizeof(App));
    a->keys=furi_message_queue_alloc(8,sizeof(InputEvent));
    a->mutex=furi_mutex_alloc(FuriMutexTypeNormal);
    State* s=&a->s;
    s->prior=-1;s->scene=-1;s->pendingBond=-1;
    Storage* st=furi_record_open(RECORD_STORAGE);
    File* file=storage_file_alloc(st);
    s->error=!storage_file_open(file,APP_ASSETS_PATH("live.bin"),FSAM_READ,FSOM_OPEN_EXISTING);
    FuriHalUsbInterface* old=furi_hal_usb_get_config();
    if(!s->error&&old==&usb_cdc_single&&!furi_hal_usb_is_locked()){
        s->usb=furi_hal_usb_set_config(&usb_cdc_dual,NULL);
        if(s->usb){
            furi_delay_ms(350);
            furi_hal_cdc_set_callbacks(1,&callbacks,a);
            a->tx=true;
        }
    }
    Gui* gui=furi_record_open(RECORD_GUI);
    ViewPort* vp=view_port_alloc();
    view_port_draw_callback_set(vp,draw,a);
    view_port_input_callback_set(vp,input,a);
    gui_add_view_port(gui,vp,GuiLayerFullscreen);
    NotificationApp* lights=furi_record_open(RECORD_NOTIFICATION);
    notification_message_block(lights,&sequence_display_backlight_enforce_on);
    uint32_t next=furi_get_tick();
    bool run=true;
    while(run){
        InputEvent e;
        uint32_t now=furi_get_tick();
        bool due=(int32_t)(now-next)>=0;
        bool key=!due&&furi_message_queue_get(a->keys,&e,next-now)==FuriStatusOk;
        furi_mutex_acquire(a->mutex,FuriWaitForever);
        if(key){a->intro=15;run=handle(s,e);}
        else{
            next=furi_get_tick()+furi_ms_to_ticks(100);
            if(a->intro<15)a->intro++;
            tick(s);
            if(s->usb&&!s->error)exchange(a);
        }
        int idx=imageFor(s);
        furi_mutex_release(a->mutex);
        if(!s->error&&idx!=s->scene){
            bool ok=idx<0||(storage_file_seek(file,idx*1024,true)&&storage_file_read(file,a->image,1024)==1024);
            furi_mutex_acquire(a->mutex,FuriWaitForever);
            if(!ok)s->error=true;
            else if(idx>=0)memcpy(s->bitmap,a->image,1024);
            s->scene=idx;
            furi_mutex_release(a->mutex);
        }
        view_port_update(vp);
    }
    view_port_enabled_set(vp,false);
    notification_message_block(lights,&sequence_display_backlight_enforce_auto);
    furi_record_close(RECORD_NOTIFICATION);
    gui_remove_view_port(gui,vp);view_port_free(vp);
    if(s->usb){
        furi_hal_cdc_set_callbacks(1,NULL,NULL);
        furi_hal_usb_set_config(old,NULL);
        furi_delay_ms(300);
    }
    storage_file_close(file);storage_file_free(file);
    furi_record_close(RECORD_STORAGE);furi_record_close(RECORD_GUI);
    furi_mutex_free(a->mutex);furi_message_queue_free(a->keys);free(a);
    return 0;
}
