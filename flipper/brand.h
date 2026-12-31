#pragma once
// Single-bit art for the stock 128 x 64 display.
static const uint8_t palmV[]={0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,1,0,0,0,8,192,7,0,0,192,255,1,225,0,0,240,255,7,241,0,0,252,255,31,240,0,0,250,253,63,120,0,0,247,254,127,124,0,128,119,255,63,60,0,0,111,255,63,30,0,192,160,255,31,31,0,192,15,224,15,15,0,224,131,255,143,7,0,0,0,0,192,7,0,0,0,0,192,3,0,224,3,254,227,97,0,224,0,254,241,49,0,0,112,0,240,48,0,0,124,0,120,24,0,0,127,124,124,12,0,192,255,60,62,14,0,240,255,0,30,6,0,252,227,0,15,3,0,252,224,136,143,1,0,60,224,129,199,1,0,0,224,193,195,0,0,0,192,225,99,0,0,0,197,225,113,0,0,0,206,243,48,0,0,0,192,251,24,0,0,0,128,123,24,0,0,0,128,63,12,0,0,0,128,63,6,0,0,0,128,31,3,0,0,0,0,15,3,0,0,0,0,143,1,0,0,0,0,7,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};

// A momentary splash. The USB exchange and the original scenes run behind it.
static void viceIntro(Canvas* c,int frame){
    canvas_clear(c);
    ink(c,true);
    int offset=frame<6?(6-frame)*(6-frame)/2:0;
    canvas_draw_xbm(c,5,4+offset,42,42,palmV);
    canvas_set_font(c,FontPrimary);
    canvas_draw_str(c,52,23,"ViceLink");
    canvas_set_font(c,FontSecondary);
    canvas_draw_str(c,53,36,"P O C K E T");
    for(int i=0;i<13;i++){
        int x=53+i*5;
        int h=i<frame?4:1;
        canvas_draw_line(c,x,44,x+h-1,45-h);
    }
    bar(c,50,14,true);
    mid(c,61,"AGII'S BROWSER MENU");
}
