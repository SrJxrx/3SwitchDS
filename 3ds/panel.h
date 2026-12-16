#ifndef DL_PANEL_H
#define DL_PANEL_H
#include <3ds.h>
#include <stdio.h>
#include <string.h>
#define RGB(r,g,b) ((u16)(((r)>>3)<<11|((g)>>2)<<5|((b)>>3)))
#define BG RGB(12,22,36)
#define PANEL RGB(26,40,60)
#define EDGE RGB(48,70,90)
#define WHITE RGB(239,246,250)
#define DIM RGB(150,177,195)
#define TEAL RGB(57,220,186)
#define BLUE RGB(85,147,242)
#define WARN RGB(255,176,90)
#define RED RGB(225,89,105)
typedef struct {u16 *fb;unsigned w,h;gfxScreen_t screen;} Canvas;
static Canvas canvas(gfxScreen_t screen){
    u16 h,w;u16 *fb=(u16*)gfxGetFramebuffer(screen,GFX_LEFT,&h,&w);
    return (Canvas){fb,w,h,screen};
}
static void rect(Canvas c,int x,int y,int w,int h,u16 color){
    if(!c.fb)return;
    if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
    if(x+w>(int)c.w)w=c.w-x;if(y+h>(int)c.h)h=c.h-y;
    if(w<=0||h<=0)return;
    for(int a=x;a<x+w;a++){
        u16 *p=c.fb+(unsigned)a*c.h+c.h-y-h;
        for(int b=0;b<h;b++)p[b]=color;
    }
}
/* Original compact 5x7 bitmap alphabet; lowercase uses uppercase forms. */
static const unsigned char glyphs[36][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
static void label(Canvas c,int x,int y,const char *s,unsigned scale,u16 color){
    for(;*s;s++,x+=6*scale){
        unsigned char ch=(unsigned char)*s;
        if(ch>='a'&&ch<='z')ch-=32;
        for(unsigned r=0;r<7;r++){
            unsigned bits=ch>='A'&&ch<='Z'?glyphs[ch-'A'][r]:ch>='0'&&ch<='9'?glyphs[26+ch-'0'][r]:
                ch=='.'?(r==6?4:0):ch==':'?((r==2||r==5)?4:0):ch=='-'?(r==3?14:0):ch=='/'?(1u<<(r*4/6)):ch=='+'?(r==3?14:r==2||r==4?4:0):0;
            for(unsigned b=0;b<5;b++)if(bits&(16u>>b))rect(c,x+b*scale,y+r*scale,scale,scale,color);
        }
    }
}
static void center(Canvas c,int x,int y,int w,const char *s,unsigned z,u16 color){
    label(c,x+(w-(int)strlen(s)*6*(int)z)/2,y,s,z,color);
}
static void button_panel(Canvas c,int x,int y,int w,int h,const char *s,u16 color,bool pressed){
    rect(c,x,y,w,h,pressed?color:PANEL);
    rect(c,x,y,w,2,color);
    center(c,x,y+(h-14)/2,w,s,2,pressed?BG:WHITE);
}
static void finish(Canvas c){
    if(c.fb)GSPGPU_FlushDataCache(c.fb,c.w*c.h*2u);
    gfxScreenSwapBuffers(c.screen,false);
}
static void menu_top(void){
    Canvas c=canvas(GFX_TOP);rect(c,0,0,400,240,BG);
    rect(c,30,45,340,150,PANEL);rect(c,30,45,340,3,TEAL);
    center(c,0,72,400,"3SwitchDS",4,WHITE);
    center(c,0,115,400,"SWITCH REMOTE PLAY",2,TEAL);
    center(c,0,148,400,"NEW NINTENDO 3DS",1,DIM);
    finish(c);gspWaitForVBlank();
}
static void menu_bottom(const char *version,const char *address,const char *notice){
    Canvas c=canvas(GFX_BOTTOM);rect(c,0,0,320,240,BG);
    label(c,12,9,"3SwitchDS",2,WHITE);label(c,244,13,version,1,DIM);
    label(c,12,37,address[0]?"LAST HOST / LAN":"HOST / LAN",1,TEAL);label(c,12,50,address[0]?address:"ENTER SWITCH IP",2,WHITE);
    button_panel(c,12,76,296,44,"A / CONNECT",TEAL,false);
    button_panel(c,12,128,144,33,"Y / EDIT IP",BLUE,false);
    button_panel(c,164,128,144,33,"X / PROBE",BLUE,false);
    button_panel(c,12,169,296,32,"SELECT / UPDATE",EDGE,false);
    label(c,12,209,notice,1,WARN);label(c,12,226,"START / EXIT",1,DIM);
    finish(c);
}
static void stream_panel(const char *ip,unsigned fps,unsigned host,unsigned client,unsigned drawms,unsigned q,unsigned drops,
                         bool pad,bool audio,bool muted,bool nearest,bool zoom,bool details,uint64_t extra,
                         int lx,int ly,int rx,int ry,unsigned cuts,unsigned audio_drops,bool fault){
    Canvas c=canvas(GFX_BOTTOM);char s[48];rect(c,0,0,320,240,BG);
    label(c,10,8,"3SwitchDS",2,WHITE);
    rect(c,224,6,86,22,PANEL);center(c,224,13,86,fault?"STALE":"LIVE",1,fault?WARN:TEAL);
    label(c,10,29,ip,1,DIM);
    rect(c,10,45,146,44,PANEL);rect(c,164,45,146,44,PANEL);
    snprintf(s,sizeof s,"%u FPS",fps);label(c,18,53,s,2,WHITE);label(c,18,75,"VIDEO",1,DIM);
    snprintf(s,sizeof s,"%u MS",host+client);label(c,172,53,s,2,WHITE);label(c,172,75,"HOST + CLIENT",1,DIM);
    label(c,10,98,pad?"PAD ON":"PAD OFF",1,pad?TEAL:WARN);label(c,112,98,muted?"MUTED":audio?"AUDIO ON":"NO AUDIO",1,audio&&!muted?TEAL:WARN);
    label(c,226,98,zoom?"ZOOM":"FIT",1,DIM);
    if(details){
        snprintf(s,sizeof s,"H %u C %u DRAW %u Q %u VDROP %u",host,client,drawms,q,drops);label(c,10,109,s,1,DIM);
        snprintf(s,sizeof s,"AUDIO CUT %u DROP %u",cuts,audio_drops);label(c,10,121,s,1,DIM);
        snprintf(s,sizeof s,"L %d %d R %d %d",lx,ly,rx,ry);label(c,10,133,s,1,DIM);
    }else{label(c,10,116,fault?"WAITING FOR FRESH VIDEO":"TAP STATUS FOR DIAGNOSTICS",1,fault?WARN:DIM);}
    static const char *names[]={"L3","R3","HOME","SHOT"};
    static const unsigned bits[]={4,5,18,19};
    for(unsigned i=0;i<4;i++)button_panel(c,4+80*i,146,72,42,names[i],TEAL,(extra&(1ull<<bits[i]))!=0);
    button_panel(c,4,194,76,42,muted?"UNMUTE":"MUTE",BLUE,false);
    button_panel(c,84,194,76,42,nearest?"SHARP":"SMOOTH",BLUE,false);
    button_panel(c,164,194,76,42,zoom?"FIT":"ZOOM",BLUE,false);
    button_panel(c,244,194,72,42,"STOP",RED,false);
    finish(c);
}
#endif
