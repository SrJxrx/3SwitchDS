/* SPDX-License-Identifier: GPL-2.0-only
 * Original 3SwitchDS interface. Pure framebuffer renderer shared with the
 * desktop screenshot/test harness; no persistent state or console APIs.
 */
#include "ui.h"
#include <stdio.h>
#include <string.h>
typedef struct { uint32_t off; uint8_t w,h; int8_t ox,oy; uint8_t adv; } UiGlyph;
typedef struct { const UiGlyph *glyphs; const uint8_t *bits; } UiFont;
#include "fonts.generated.h"
typedef uint32_t Color;
#define RGB(r,g,b) (UINT32_C(0xff000000)|((uint32_t)(r))|((uint32_t)(g)<<8)|((uint32_t)(b)<<16))
static const Color BG=RGB(12,22,36), PANEL=RGB(22,37,55), BORDER=RGB(43,64,86), TEXT=RGB(236,246,253), MUTED=RGB(156,181,204), TEAL=RGB(113,232,207), BLUE=RGB(127,182,250), GOLD=RGB(255,204,118), BAD=RGB(255,153,151), DARK=RGB(12,27,40), GOOD_BG=RGB(31,66,64), WARN_BG=RGB(77,57,33);
typedef struct { uint32_t *pixels; int stride; } Canvas;
static int clip(int v,int a,int b){return v<a?a:v>b?b:v;}
static void rect(Canvas c,int x,int y,int w,int h,Color color){
    const int xa=clip(x,0,UI_W),xb=clip(x+w,0,UI_W),ya=clip(y,0,UI_H),yb=clip(y+h,0,UI_H);
    for(int yy=ya;yy<yb;++yy){uint32_t *p=c.pixels+yy*c.stride;
        for(int xx=xa;xx<xb;++xx)p[xx]=color;
    }
}
static void roundbox(Canvas c,int x,int y,int w,int h,int r,Color color){
    r=clip(r,0,(w<h?w:h)/2);
    if(!r){rect(c,x,y,w,h,color);return;}
    for(int yy=0;yy<h;yy++){
        int dy=yy<r?r-1-yy:yy>=h-r?yy-(h-r):0;
        int dx=0;
        if(dy)while(dx<r && (r-dx-1)*(r-dx-1)+dy*dy>r*r)dx++;
        rect(c,x+dx,y+yy,w-2*dx,1,color);
    }
}
static void card(Canvas c,int x,int y,int w,int h){
    roundbox(c,x,y,w,h,20,BORDER);
    roundbox(c,x+1,y+1,w-2,h-2,19,PANEL);
}
static int width(const UiFont *font,const char *s){
    int n=0;for(;*s;s++){unsigned k=(unsigned char)*s;if(k<32||k>126)k='?';n+=font->glyphs[k-32].adv;}return n;
}
static Color blend(Color dst,Color color,int a){
    const int z=255-a;
    return RGB(((dst&255)*z+(color&255)*a+127)/255,(((dst>>8)&255)*z+((color>>8)&255)*a+127)/255,
               (((dst>>16)&255)*z+((color>>16)&255)*a+127)/255);
}
static void text(Canvas c,const UiFont *font,int x,int baseline,const char *s,Color color,int maxw){
    const int end=x+maxw;
    for(;*s;s++){
        unsigned k=(unsigned char)*s;if(k<32||k>126)k='?';
        const UiGlyph *g=&font->glyphs[k-32];if(x+g->adv>end)break;
        const uint8_t *a=font->bits+g->off;
        for(int yy=0;yy<g->h;yy++){
            const int py=baseline+g->oy+yy;if(py<0||py>=UI_H)continue;
            for(int xx=0;xx<g->w;xx++){
                const int px=x+g->ox+xx,alpha=a[yy*g->w+xx];
                if(px<0||px>=UI_W||px>=end||!alpha)continue;
                uint32_t *d=c.pixels+py*c.stride+px;
                *d=alpha==255?color:blend(*d,color,alpha);
            }
        }
        x+=g->adv;
    }
}
static void chip(Canvas c,int right,int y,const char *s,Color fg,Color bg){
    int w=width(&font_label,s)+36;roundbox(c,right-w,y,w,38,19,bg);
    text(c,&font_label,right-w+18,y+25,s,fg,w-32);
}
static void key(Canvas c,int x,int y,const char *s){
    roundbox(c,x,y,36,36,10,DARK);
    text(c,&font_label,x+(36-width(&font_label,s))/2,y+24,s,TEAL,34);
}
static void switch_control(Canvas c,int x,int y,bool on){
    roundbox(c,x,y,72,38,19,on?GOOD_BG:BORDER);
    roundbox(c,x+(on?38:4),y+4,30,30,15,on?TEAL:MUTED);
}
static void control(Canvas c,int x,int y,const char *title,const char *detail,const char *button,bool on){
    card(c,x,y,584,128);
    text(c,&font_subhead,x+22,y+38,title,TEXT,410);
    text(c,&font_body,x+22,y+77,detail,MUTED,538);
    switch_control(c,x+490,y+14,on);
    key(c,x+22,y+87,button);
    text(c,&font_small,x+70,y+111,on?"On  /  Toggle":"Off  /  Toggle",on?TEAL:MUTED,450);
}
UiAction ui_hit(int x,int y){
    if(y>=425&&y<553){
        if(x>=44&&x<628)return UI_STREAM;
        if(x>=652&&x<1236)return UI_BOOT;
    }
    if(y>=657&&y<707){
        if(x>=44&&x<225)return UI_REFRESH;
        if(x>=400&&x<690)return UI_UPDATE;
        if(x>=1015&&x<1236)return UI_EXIT;
    }
    return UI_NONE;
}
void ui_draw(uint32_t *pixels,int stride,const UiState *s){
    Canvas c={pixels,stride};
    rect(c,0,0,UI_W,UI_H,BG);
    /* restrained logo and connection status */
    roundbox(c,44,32,62,62,17,RGB(30,65,81));
    roundbox(c,55,44,40,23,5,TEAL);roundbox(c,59,48,32,15,3,DARK);
    rect(c,73,67,4,7,TEAL);roundbox(c,62,74,26,10,3,BLUE);
    text(c,&font_title,124,64,"3SwitchDS Host",TEXT,740);
    text(c,&font_small,126,91,"Nintendo Switch  /  New 3DS Remote Play",MUTED,760);
    const char *headline,*detail,*status;
    Color accent,background;
    if(!s->installed){headline="Host files missing";detail="Copy the atmosphere and switch folders from the ZIP.";status="INSTALL REQUIRED";accent=BAD;background=WARN_BG;}
    else if(s->conflict){headline="Original Frame Tap is active";detail="Disable its auto-start and restart the console.";status="CONFLICT";accent=GOLD;background=WARN_BG;}
    else if(s->ready){headline=s->viewer?"New 3DS connected":s->enabled?"Ready to connect":"Remote play paused";detail=s->viewer?"Video and controller session is active.":s->enabled?"Open 3SwitchDS on your New 3DS and connect.":"Enable remote play to accept a session.";status=s->viewer?"CONNECTED":s->enabled?"HOST READY":"PAUSED";accent=TEAL;background=GOOD_BG;}
    else if(!s->boot){headline="Host is not running";detail="Enable Start at boot (Y), then restart the Switch.";status="AUTO-START OFF";accent=GOLD;background=WARN_BG;}
    else if(strcmp(s->launcher,"low-memory")==0){headline="Not enough system memory";detail="Disable unused sysmodules and restart the Switch.";status="LOW MEMORY";accent=GOLD;background=WARN_BG;}
    else if(strcmp(s->launcher,"failed")==0){headline="Could not start host";detail="Check config/3switchds/launcher.txt for the error.";status="START FAILED";accent=BAD;background=WARN_BG;}
    else if(!s->pm_ok){headline="Process status unavailable";detail="Open with full-memory Homebrew Menu and refresh.";status="CHECK HOST";accent=GOLD;background=WARN_BG;}
    else {headline="Waiting for host";detail="Restart if just enabled, wait 30 seconds, and refresh.";status="STARTING";accent=GOLD;background=WARN_BG;}
    chip(c,1236,33,status,accent,background);
    text(c,&font_small,1092,94,"Host v0.1.1 beta",MUTED,155);
    rect(c,44,113,1192,1,BORDER);
    /* main connection display */
    card(c,44,133,776,171);
    text(c,&font_label,70,170,"SWITCH IP ADDRESS",MUTED,650);
    text(c,&font_ip,70,237,s->network?s->ip:"Not connected",TEXT,718);
    text(c,&font_body,73,277,s->network?"Port 9950   |   Use this IP on your New 3DS":"Connect your Switch to Wi-Fi first.",s->network?TEAL:GOLD,710);
    card(c,844,133,392,171);
    text(c,&font_label,868,170,"VIDEO PROFILE",MUTED,342);
    text(c,&font_title,868,214,"512 x 288",TEXT,345);
    text(c,&font_body,868,249,"Up to 30 fps  |  H.264 Main",MUTED,348);
    text(c,&font_small,868,280,s->live[0]?s->live:"New 3DS optimized",s->live[0]?TEAL:BLUE,348);
    /* next action / warning */
    roundbox(c,44,323,1192,83,16,background);roundbox(c,44,323,6,83,3,accent);
    text(c,&font_subhead,70,357,headline,accent,1144);
    text(c,&font_body,70,386,s->notice[0]?s->notice:detail,TEXT,1140);
    control(c,44,425,"Remote play",s->ready?"Allow or pause 3DS streaming.":"Preference saved for next host start.","A",s->enabled);
    control(c,652,425,"Start at boot","Restart the console to apply this setting.","Y",s->boot);
    /* compact diagnostic row */
    card(c,44,570,1192,73);
    const char *labels[]={"COMPONENTS","BACKGROUND HOST","3DS VIEWER","LAUNCHER RESULT"};
    const char *values[]={s->installed?"Installed":"Missing",s->ready?"Running":"Not ready",s->viewer?"Connected":"Waiting",s->launcher};
    const Color colors[]={s->installed?TEAL:BAD,s->ready?TEAL:GOLD,s->viewer?TEAL:MUTED,MUTED};
    for(int i=0;i<4;i++){
        int x=68+i*299;if(i)rect(c,x-16,584,1,45,BORDER);
        text(c,&font_label,x,594,labels[i],MUTED,266);
        text(c,&font_body,x,622,values[i],colors[i],266);
    }
    key(c,44,664,"X");text(c,&font_body,93,690,"Refresh",TEXT,130);
    key(c,444,664,"L");text(c,&font_body,492,690,"Updates",TEXT,180);
    key(c,1028,664,"+");text(c,&font_body,1076,690,"Exit to HOME",TEXT,160);
}
