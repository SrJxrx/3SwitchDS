#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <malloc.h>
#include <unistd.h>
#include "link.h"
#include "h264.h"
#include "sft.h"

#define NET_MEM 0x100000
#define NAL_CAP DL_SFT_CAP
#define MAX_WORK (32u*1024u*1024u)
/* libctru owns this handle. Poll the same documented MVD command 9 without
 * resending output config on every BUSY response. Never open another session. */
extern Handle mvdstdHandle;
static Result poll_mvd(void){
    if(!mvdstdHandle)return -1;
    u32 *cmd=getThreadCommandBuffer();
    cmd[0]=IPC_MakeHeader(0x9,1,2);cmd[1]=0;
    cmd[2]=IPC_Desc_SharedHandles(1);cmd[3]=CUR_PROCESS_HANDLE;
    Result rc=svcSendSyncRequest(mvdstdHandle);
    return R_FAILED(rc)?rc:(Result)cmd[1];
}
typedef struct {
    bool active, have_sps, have_pps, have_idr, fatal;
    uint8_t sps_cache[256],pps_cache[256];
    size_t sps_len,pps_len;
    dl_sps sps;
    MVDSTD_Config config;
    void *in_raw,*out_raw;
    uint8_t *in;
    uint16_t *out;
    size_t pixels,bytes;
    Result last;
    unsigned shown,errors;
} Decoder;
static char ip[16]="";
/* Never swap the video surface when only the diagnostic console changes. */
static void ui(void){
    u8 *fb=gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);
    if(fb)GSPGPU_FlushDataCache(fb,320u*240u*3u);
    gfxScreenSwapBuffers(GFX_BOTTOM,false);
    gspWaitForVBlank();
}
static bool smooth=true;
static void *mvd_ptr(void *p){
    if(!p||((uintptr_t)p&0xf0000000u)==0x30000000u)return p;
    return osConvertOldLINEARMemToNew(p);
}
static void close_decoder(Decoder *d){
    if(d->active)mvdstdExit();
    if(d->in_raw)linearFree(d->in_raw);
    if(d->out_raw)linearFree(d->out_raw);
    d->active=d->have_sps=d->have_pps=d->have_idr=false;
    d->sps_len=d->pps_len=0;
    d->in_raw=d->out_raw=NULL;d->in=NULL;d->out=NULL;d->pixels=d->bytes=0;
}
static int level_id(unsigned n){
    switch(n){
        case 10:return MVD_H264_LEVEL_1_0;case 11:return MVD_H264_LEVEL_1_1;
        case 12:return MVD_H264_LEVEL_1_2;case 13:return MVD_H264_LEVEL_1_3;
        case 20:return MVD_H264_LEVEL_2_0;case 21:return MVD_H264_LEVEL_2_1;
        case 22:return MVD_H264_LEVEL_2_2;case 30:return MVD_H264_LEVEL_3_0;
        case 31:return MVD_H264_LEVEL_3_1;case 32:return MVD_H264_LEVEL_3_2;
        case 40:return MVD_H264_LEVEL_4_0;case 41:return MVD_H264_LEVEL_4_1;
        case 42:return MVD_H264_LEVEL_4_2;default:return -1;
    }
}
/* Conservative progressive Baseline/Main envelope inspired by the
 * hardware-validated 3DSRP restrictions. 720p High is not passed to MVD.
 * No cropping until padded output/cropping is implemented and verified. */
static bool allowed(const dl_sps *s){
    uint64_t mb=(uint64_t)(s->coded_width/16)*(s->coded_height/16);
    return s->width>=48&&s->height>=48&&s->coded_width==s->width&&s->coded_height==s->height&&
           s->width<=848&&s->height<=480&&s->progressive&&s->chroma==1&&s->bit_depth==8&&
           s->refs<=4&&mb<=1700&&mb*s->refs*384<=6u*1024u*1024u&&
           (s->profile==66||s->profile==77)&&s->level<=31&&level_id(s->level)>=0;
}
static bool same_format(const dl_sps *a,const dl_sps *b){
    return a->width==b->width&&a->height==b->height&&a->profile==b->profile&&a->level==b->level&&a->refs==b->refs;
}
static bool open_decoder(Decoder *d,const dl_sps *s){
    close_decoder(d);
    d->sps=*s;
    d->pixels=(size_t)s->coded_width*s->coded_height;d->bytes=d->pixels*2;
    d->in_raw=linearMemAlign(NAL_CAP+64,128);
    d->out_raw=linearMemAlign(d->bytes,128);
    d->in=mvd_ptr(d->in_raw);d->out=mvd_ptr(d->out_raw);
    if(!d->in||!d->out||((uintptr_t)d->in&0xf0000000u)!=0x30000000u||
       ((uintptr_t)d->out&0xf0000000u)!=0x30000000u||!osConvertVirtToPhys(d->in)||!osConvertVirtToPhys(d->out)){
        printf("MVD linear memory unavailable\n");goto fail;
    }
    MVDSTD_CalculateWorkBufSizeConfig size_cfg={0};
    size_cfg.level.enable=true;
    size_cfg.level.flag=MVD_CALC_WITH_LEVEL_FLAG_ENABLE_CALC|MVD_CALC_WITH_LEVEL_FLAG_ENABLE_EXTRA_OP|MVD_CALC_WITH_LEVEL_FLAG_UNK;
    size_cfg.level.level=(u8)level_id(s->level);
    size_cfg.width=s->coded_width;size_cfg.height=s->coded_height;
    u32 work=0;
    d->last=mvdstdCalculateBufferSize(&size_cfg,&work);
    printf("MVD work: %08lx / %lu bytes\n",(unsigned long)d->last,(unsigned long)work);ui();
    if(d->last||!work||work>MAX_WORK)goto fail;
    d->last=mvdstdInit(MVDMODE_VIDEOPROCESSING,MVD_INPUT_H264,MVD_OUTPUT_BGR565,work,NULL);
    printf("MVD init: %08lx\n",(unsigned long)d->last);ui();
    if(d->last)goto fail;
    d->active=true;
    mvdstdGenerateDefaultConfig(&d->config,s->coded_width,s->coded_height,s->coded_width,s->coded_height,NULL,NULL,NULL);
    d->config.physaddr_outdata0=osConvertVirtToPhys(d->out);
    return true;
fail:
    printf("MVD setup stopped: %08lx\n",(unsigned long)d->last);
    close_decoder(d);d->fatal=true;d->errors++;return false;
}
/* Center-aligned fixed-point sample coordinates. No division inside the
 * pixel loop. Each RGB565 channel is interpolated without cross-channel carry. */
typedef struct { unsigned lo,hi,weight; } Sample;
static Sample sample(unsigned at,unsigned src,unsigned dst){
    int32_t q=(int32_t)(((2u*at+1u)*src*16u)/dst)-16;
    if(q<=0)return (Sample){0,0,0};
    if((uint32_t)q>=((src-1u)<<5))return (Sample){src-1u,src-1u,0};
    unsigned lo=(uint32_t)q>>5;
    return (Sample){lo,lo+1u,(uint32_t)q&31u};
}
static inline u16 mix565(u16 a,u16 b,unsigned w){
    unsigned v=32u-w;
    unsigned rb=((a&0xf81fu)*v+(b&0xf81fu)*w)>>5;
    unsigned g=((a&0x07e0u)*v+(b&0x07e0u)*w)>>5;
    return (u16)((rb&0xf81fu)|(g&0x07e0u));
}
static bool draw(const Decoder *d){
    u16 h,w;u16 *fb=(u16*)gfxGetFramebuffer(GFX_TOP,GFX_LEFT,&h,&w);
    if(!fb||w!=400||h!=240)return false;
    const unsigned sw=d->sps.width,sh=d->sps.height,stride=d->sps.coded_width;
    unsigned dw=400,dh=sh*400/sw;
    if(dh>240){dh=240;dw=sw*240/sh;}
    if(!dw||!dh)return false;
    unsigned left=(400-dw)/2,top=(240-dh)/2;
    Sample xs[400],ys[240];
    for(unsigned x=0;x<dw;x++)xs[x]=sample(x,sw,dw);
    for(unsigned y=0;y<dh;y++){
        ys[y]=sample(y,sh,dh);
        ys[y].lo*=stride;ys[y].hi*=stride;
    }
    /* gfxGetFramebuffer returns the back buffer when double buffering is on.
     * Finish every pixel (including letterbox), flush, then present at VBlank. */
    memset(fb,0,400u*240u*sizeof(*fb));
    for(unsigned x=0;x<dw;x++){
        u16 *column=fb+(x+left)*240;
        const Sample sx=xs[x];
        for(unsigned y=0;y<dh;y++){
            const Sample sy=ys[y];
            u16 value;
            if(smooth){
                u16 a=mix565(d->out[sy.lo+sx.lo],d->out[sy.lo+sx.hi],sx.weight);
                u16 b=mix565(d->out[sy.hi+sx.lo],d->out[sy.hi+sx.hi],sx.weight);
                value=mix565(a,b,sy.weight);
            }else{
                unsigned row=sy.weight>=16?sy.hi:sy.lo,col=sx.weight>=16?sx.hi:sx.lo;
                value=d->out[row+col];
            }
            column[239u-y-top]=value;
        }
    }
    if(R_FAILED(GSPGPU_FlushDataCache(fb,400u*240u*sizeof(*fb))))return false;
    gfxScreenSwapBuffers(GFX_TOP,false);
    /* Wait for the swap to latch before reusing the preceding scanout buffer. */
    gspWaitForVBlank();
    return true;
}
static void clear_top(void){
    for(unsigned i=0;i<2;i++){
        u8 *fb=gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL);
        if(fb){memset(fb,0,400u*240u*2u);GSPGPU_FlushDataCache(fb,400u*240u*2u);}
        gfxScreenSwapBuffers(GFX_TOP,false);
        gspWaitForVBlank();
    }
}
static bool pixels_written(const Decoder *d){
    for(size_t i=0;i<d->pixels;i+=4093)if(d->out[i]!=0x5aa5)return true;
    return d->pixels&&d->out[d->pixels-1]!=0x5aa5;
}
static bool feed(Decoder *d,const dl_nal *n){
    if(!d->active||n->size>NAL_CAP-3) return false;
    d->in[0]=d->in[1]=0;d->in[2]=1;
    memcpy(d->in+3,n->data,n->size);memset(d->in+3+n->size,0,64);
    if(R_FAILED(GSPGPU_FlushDataCache(d->in,n->size+67)))return false;
    d->last=mvdstdProcessVideoFrame(d->in,n->size+3,0,NULL);
    return MVD_CHECKNALUPROC_SUCCESS(d->last);
}
static bool prepare_picture(Decoder *d){
    for(size_t i=0;i<d->pixels;i++)d->out[i]=0x5aa5;
    return R_SUCCEEDED(GSPGPU_FlushDataCache(d->out,d->bytes));
}
static bool render_picture(Decoder *d){
    if(R_FAILED(GSPGPU_InvalidateDataCache(d->out,d->bytes)))return false;
    if(pixels_written(d)){if(!draw(d))return false;d->shown++;return true;}
    for(unsigned i=0;i<65;i++){
        d->last=poll_mvd();
        if(R_FAILED(GSPGPU_InvalidateDataCache(d->out,d->bytes)))return false;
        if(pixels_written(d)){if(!draw(d))return false;d->shown++;return true;}
        if(d->last!=MVD_STATUS_BUSY)return d->last==MVD_STATUS_OK; /* Empty output may be delayed. */
        svcSleepThread(1000000);
    }
    return false;
}
/* One complete access unit per video packet. Parameter NALs go separately;
 * all picture slices are assembled before the hardware sees the picture. */
static void decode_packet(Decoder *d,const uint8_t *data,size_t n,bool decode,dl_sps *last,unsigned *sps_count,unsigned *idr){
    size_t pos=0;dl_nal nal;bool picture=false,key=false;
    /* Validate parameter sets before submitting any picture. */
    while(dl_next_nal(data,n,&pos,&nal)){
        if(nal.type==7){
            dl_sps s;
            if(!dl_parse_sps(nal.data,nal.size,&s)){
                if(decode){close_decoder(d);d->fatal=true;d->errors++;}
                continue;
            }
            *last=s;(*sps_count)++;
            if(!decode||d->fatal)continue;
            if(!allowed(&s)){close_decoder(d);d->sps=s;continue;}
            if(nal.size>sizeof d->sps_cache)goto failed;
            bool changed=d->have_sps&&(d->sps_len!=nal.size||memcmp(d->sps_cache,nal.data,nal.size));
            if(!d->active||!same_format(&s,&d->sps)||changed){
                if(!open_decoder(d,&s))continue;
            }
            if(!d->have_sps){
                if(!feed(d,&nal))goto failed;
                memcpy(d->sps_cache,nal.data,nal.size);d->sps_len=nal.size;d->have_sps=true;
            }
        }else if(nal.type==8&&decode&&d->active&&d->have_sps){
            if(nal.size>sizeof d->pps_cache)goto failed;
            if(d->have_pps){
                if(d->pps_len!=nal.size||memcmp(d->pps_cache,nal.data,nal.size))goto failed;
            }else{
                if(!feed(d,&nal))goto failed;
                memcpy(d->pps_cache,nal.data,nal.size);d->pps_len=nal.size;d->have_pps=true;
            }
        }else if(nal.type==5||nal.type==1){
            picture=true;if(nal.type==5){key=true;(*idr)++;}
        }
    }
    if(!picture||!decode||!d->active||!d->have_sps||!d->have_pps)return;
    if(!d->have_idr&&!key)return;
    size_t total=0;pos=0;
    while(dl_next_nal(data,n,&pos,&nal)){
        if(nal.type==7||nal.type==8)continue;
        if(nal.size>NAL_CAP-3||total>NAL_CAP-3-nal.size)goto failed;
        d->in[total++]=0;d->in[total++]=0;d->in[total++]=1;
        memcpy(d->in+total,nal.data,nal.size);total+=nal.size;
    }
    if(!total||!prepare_picture(d))goto failed;
    memset(d->in+total,0,64);
    if(R_FAILED(GSPGPU_FlushDataCache(d->in,total+64)))goto failed;
    d->last=MVDSTD_SetConfig(&d->config);
    if(d->last!=MVD_STATUS_OK&&d->last!=0)goto failed;
    d->last=mvdstdProcessVideoFrame(d->in,total,0,NULL);
    /* The initial IDR may be reported incomplete; retry once only. */
    if(!d->have_idr&&d->last==MVD_STATUS_INCOMPLETEPROCESSING)
        d->last=mvdstdProcessVideoFrame(d->in,total,0,NULL);
    if(!MVD_CHECKNALUPROC_SUCCESS(d->last))goto failed;
    d->have_idr=true;
    if(!render_picture(d))goto failed;
    return;
failed:
    printf("MVD stopped: %08lx\n",(unsigned long)d->last);
    close_decoder(d);d->fatal=true;d->errors++;
}
static bool keyboard(void){
    SwkbdState kb;swkbdInit(&kb,SWKBD_TYPE_WESTERN,2,15);
    swkbdSetHintText(&kb,"Switch Frame Tap IPv4");swkbdSetInitialText(&kb,ip);
    swkbdSetButton(&kb,SWKBD_BUTTON_LEFT,"Cancel",false);
    swkbdSetButton(&kb,SWKBD_BUTTON_RIGHT,"Connect",true);
    return swkbdInputText(&kb,ip,sizeof ip)==SWKBD_BUTTON_RIGHT;
}
static int32_t axis(s16 v){
    if(v>-11&&v<11)return 0;
    int32_t n=(int32_t)v*32767/150;
    return n>32767?32767:n<-32767?-32767:n;
}
static int send_pad(int fd,bool active,u32 held,bool home){
    uint64_t mask=0;
    if(held&KEY_A)mask|=1ull<<0;if(held&KEY_B)mask|=1ull<<1;
    if(held&KEY_X)mask|=1ull<<2;if(held&KEY_Y)mask|=1ull<<3;
    if(held&KEY_L)mask|=1ull<<6;if(held&KEY_R)mask|=1ull<<7;
    if(held&KEY_ZL)mask|=1ull<<8;if(held&KEY_ZR)mask|=1ull<<9;
    if(held&KEY_START)mask|=1ull<<10;if(held&KEY_SELECT)mask|=1ull<<11;
    if(held&KEY_DLEFT)mask|=1ull<<12;if(held&KEY_DUP)mask|=1ull<<13;
    if(held&KEY_DRIGHT)mask|=1ull<<14;if(held&KEY_DDOWN)mask|=1ull<<15;
    if(home)mask|=1ull<<18;
    circlePosition left={0},right={0};hidCircleRead(&left);hidCstickRead(&right);
    uint8_t msg[32];dl_sft_pad(msg,active,mask,axis(left.dx),axis(left.dy),axis(right.dx),axis(right.dy));
    return dl_io(fd,msg,sizeof msg,true,800);
}
static void run(bool decode,bool control){
    consoleClear();printf("Frame Tap %s:%d\nConnecting...\n",ip,DL_SFT_PORT);ui();
    int fd=dl_connect_port(ip,DL_SFT_PORT);
    if(fd<0){printf("Connect: %s errno=%d\n",dl_net_stage(),errno);return;}
    printf("TCP connected; SFTR v2\n");ui();
    uint8_t *packet=malloc(DL_SFT_CAP);
    if(!packet){printf("No receive memory\n");close(fd);return;}
    Decoder d={0};dl_sps last={0};
    unsigned packets=0,video=0,audio=0,keys=0,sps_count=0,idr=0;
    uint64_t bytes=0;bool takes_pad=false,pad_active=false;
    u64 start=osGetTime(),last_ui=0,last_input=0;
    unsigned prev_shown=0;char reason[65]="";
    (void)dl_sft_keyframe(fd);
    while(aptMainLoop()){
        hidScanInput();u32 held=hidKeysHeld(),down=hidKeysDown();
        bool home=false;
        if((held&(KEY_START|KEY_SELECT))==(KEY_START|KEY_SELECT))break;
        if(held&KEY_TOUCH){
            touchPosition t;hidTouchRead(&t);
            if(decode&&(down&KEY_TOUCH)&&t.py<180)smooth=!smooth;
            if(t.py>=180&&t.px>=160)break;
            home=t.py>=180&&t.px<160;
        }
        if(!control && (down&KEY_B))break;
        u64 now=osGetTime();
        if(control&&takes_pad&&(!pad_active||now-last_input>=30)){
            if(send_pad(fd,true,held,home)<0){printf("Input send failed\n");break;}
            pad_active=true;last_input=now;
        }else if(pad_active&&!takes_pad){
            (void)send_pad(fd,false,0,false);pad_active=false;
        }
        dl_sft_packet h;
        int r=dl_sft_read(fd,&h,packet,DL_SFT_CAP);
        if(r<0){printf("Read %d; errno=%d (%s)\n",r,errno,dl_net_stage());break;}
        packets++;bytes+=h.length+32;
        if(!(h.flags&DL_SFT_AUDIO)||(h.flags&DL_SFT_STATUS))takes_pad=(h.flags&DL_SFT_INPUT)!=0;
        if(h.flags&DL_SFT_STATUS){
            size_t m=h.length>8?h.length-8:0;
            if(m>64)m=64;memcpy(reason,packet+8,m);reason[m]='\0';
        }else if(h.flags&DL_SFT_AUDIO){audio++;}
        else if(h.flags&DL_SFT_VIDEO){
            video++;if(h.flags&DL_SFT_KEY)keys++;
            decode_packet(&d,packet,h.length,decode,&last,&sps_count,&idr);
        }
        now=osGetTime();
        if(now-last_ui>=1000){
            unsigned fps=(unsigned)((d.shown-prev_shown)*1000ull/(now-last_ui));
            prev_shown=d.shown;last_ui=now;
            consoleClear();
            printf("DualLink Frame Tap v0.4.1\n");
            printf("Mode %s | input %s\n",decode?"MVD":"Probe",pad_active?"ON":takes_pad?"available":"off");
            printf("TCP %s:%d\n",ip,DL_SFT_PORT);
            if(sps_count)printf("%ux%u p%u L%u refs%u\n",last.width,last.height,last.profile,last.level,last.refs);
            else printf("Waiting for H264 SPS...\n");
            printf("Video %u IDR %u SPS %u\nAudio %u (discarded)\n",video,idr,sps_count,audio);
            printf("Bytes %llu | recv %u\n",(unsigned long long)bytes,packets);
            if(decode)printf("MVD %s | frames %u / ~%ufps\nstatus %08lx | err %u\n",d.active?"active":d.fatal?"stopped":"waiting",d.shown,fps,(unsigned long)d.last,d.errors);
            else printf("Probe only: no decoding\n");
            if(sps_count&&!allowed(&last))printf("Stream not 3DS-compatible.\nNeeds <=848x480 Baseline/Main.\n");
            if(reason[0])printf("Status: %.37s\n",reason);
            printf("Filter: %s (tap above)\n",smooth?"bilinear":"nearest");
            printf("START+SELECT: disconnect\nTouch bottom left: HOME\nTouch bottom right: stop\n");
            ui();
        }
        if(!decode&&!control&&now-start>30000)break;
    }
    if(pad_active)(void)send_pad(fd,false,0,false);
    close(fd);free(packet);close_decoder(&d);
    printf("\nEnded: %u video, %u shown\n",video,d.shown);
}
int main(void){
    gfxInit(GSP_RGB565_OES,GSP_BGR8_OES,false);
    gfxSetDoubleBuffering(GFX_TOP,true);consoleInit(GFX_BOTTOM,NULL);
    gfxSetDoubleBuffering(GFX_BOTTOM,false);clear_top();
    bool is_new=false;
    if(R_FAILED(APT_CheckNew3DS(&is_new))||!is_new){
        printf("New Nintendo 3DS required.\n");
        while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;ui();}gfxExit();return 1;
    }
    osSetSpeedupEnable(true);
    u32 *mem=memalign(0x1000,NET_MEM);Result rc=mem?socInit(mem,NET_MEM):-1;
    if(R_FAILED(rc)){printf("SOC init error %08lx\n",(unsigned long)rc);while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;ui();}free(mem);gfxExit();return 1;}
    printf("DualLink Frame Tap v0.4.1\nA: guarded video\nY: guarded video + controls\nX: stream probe (30 sec)\nSTART: exit\n");
    while(aptMainLoop()){
        hidScanInput();u32 down=hidKeysDown();
        if(down&KEY_START)break;
        if((down&(KEY_A|KEY_X|KEY_Y))&&keyboard()){
            run(!(down&KEY_X),(down&KEY_Y)!=0);
            printf("A: video Y: play X: probe\nSTART: exit\n");
        }
        ui();
    }
    socExit();free(mem);gfxExit();return 0;
}
