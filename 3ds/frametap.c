#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdatomic.h>
#include <string.h>
#include <errno.h>
#include <malloc.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include "pad.h"
#include "audio_pcm.h"
#include "host_settings.h"
#include "panel.h"
#include "link.h"
#include "h264.h"
#include "sft.h"
#ifdef DL_CIA
#include "version.h"
bool dl_update(bool manual);
#define DL_APP_VERSION DL_CIA_VERSION_TEXT
#else
#define DL_APP_VERSION "0.5.1"
#endif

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
    if(fb)GSPGPU_FlushDataCache(fb,320u*240u*2u);
    gfxScreenSwapBuffers(GFX_BOTTOM,false);
    gspWaitForVBlank();
}
static bool smooth=true, zoom=false;
static unsigned pan_x=160,pan_y=72;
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
        d->last=-1;goto fail;
    }
    MVDSTD_CalculateWorkBufSizeConfig size_cfg={0};
    size_cfg.level.enable=true;
    size_cfg.level.flag=MVD_CALC_WITH_LEVEL_FLAG_ENABLE_CALC|MVD_CALC_WITH_LEVEL_FLAG_ENABLE_EXTRA_OP|MVD_CALC_WITH_LEVEL_FLAG_UNK;
    size_cfg.level.level=(u8)level_id(s->level);
    size_cfg.width=s->coded_width;size_cfg.height=s->coded_height;
    u32 work=0;
    d->last=mvdstdCalculateBufferSize(&size_cfg,&work);
    /* Decoder is worker-owned; diagnostics are published by the UI thread. */
    if(d->last||!work||work>MAX_WORK)goto fail;
    d->last=mvdstdInit(MVDMODE_VIDEOPROCESSING,MVD_INPUT_H264,MVD_OUTPUT_BGR565,work,NULL);
    
    if(d->last)goto fail;
    d->active=true;
    mvdstdGenerateDefaultConfig(&d->config,s->coded_width,s->coded_height,s->coded_width,s->coded_height,NULL,NULL,NULL);
    d->config.physaddr_outdata0=osConvertVirtToPhys(d->out);
    return true;
fail:
    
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
static bool draw(const u16 *pixels,unsigned sw,unsigned sh,unsigned stride){
    u16 h,w;u16 *fb=(u16*)gfxGetFramebuffer(GFX_TOP,GFX_LEFT,&h,&w);
    if(!fb||w!=400||h!=240)return false;
    if(!pixels||!sw||!sh||stride<sw)return false;
    unsigned cw=sw,ch=sh,cx=0,cy=0;
    if(zoom&&sw>400&&sh>225){
        cw=400;ch=225;
        int x=(int)(pan_x*sw/320u)-(int)cw/2;
        int y=(int)(pan_y*sh/144u)-(int)ch/2;
        cx=(unsigned)(x<0?0:x>(int)(sw-cw)?(int)(sw-cw):x);
        cy=(unsigned)(y<0?0:y>(int)(sh-ch)?(int)(sh-ch):y);
    }
    unsigned dw=400,dh=ch*400/cw;
    if(dh>240){dh=240;dw=cw*240/ch;}
    if(!dw||!dh)return false;
    unsigned left=(400-dw)/2,top=(240-dh)/2;
    Sample xs[400],ys[240];
    for(unsigned x=0;x<dw;x++){xs[x]=sample(x,cw,dw);xs[x].lo+=cx;xs[x].hi+=cx;}
    for(unsigned y=0;y<dh;y++){
        ys[y]=sample(y,ch,dh);
        ys[y].lo=(ys[y].lo+cy)*stride;ys[y].hi=(ys[y].hi+cy)*stride;
    }
    /* Scale row-major first, then transpose small tiles into the rotated LCD
     * framebuffer. This avoids three source-stride reads per display pixel.
     * Reuse bounded static scratch; remain CPU-only and keep the proven swap. */
    static u16 horizontal[480][400],scaled[240][400];
    for(unsigned y=0;y<ch;y++){
        const u16 *src=pixels+(cy+y)*stride;
        u16 *dst=horizontal[y];
        for(unsigned x=0;x<dw;x++){
            Sample t=xs[x];
            dst[x]=smooth?mix565(src[t.lo],src[t.hi],t.weight):src[t.weight>=16?t.hi:t.lo];
        }
    }
    for(unsigned y=0;y<dh;y++){
        Sample t=ys[y];
        const u16 *a=horizontal[t.lo/stride-cy],*b=horizontal[t.hi/stride-cy];
        u16 *dst=scaled[y];
        if(smooth)for(unsigned x=0;x<dw;x++)dst[x]=mix565(a[x],b[x],t.weight);
        else memcpy(dst,t.weight>=16?b:a,dw*sizeof(u16));
    }
    memset(fb,0,400u*240u*sizeof(*fb));
    for(unsigned yy=0;yy<dh;yy+=8)for(unsigned xx=0;xx<dw;xx+=8){
        unsigned ye=yy+8<dh?yy+8:dh,xe=xx+8<dw?xx+8:dw;
        for(unsigned x=xx;x<xe;x++){
            u16 *column=fb+(x+left)*240;
            for(unsigned y=yy;y<ye;y++)column[239u-y-top]=scaled[y][x];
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
    if(pixels_written(d)){d->shown++;return true;}
    for(unsigned i=0;i<65;i++){
        d->last=poll_mvd();
        if(R_FAILED(GSPGPU_InvalidateDataCache(d->out,d->bytes)))return false;
        if(pixels_written(d)){d->shown++;return true;}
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
    
    close_decoder(d);d->fatal=true;d->errors++;
}
/* A bounded SPSC queue: receive never waits for the decoder. If it fills,
 * invalidate queued dependent AUs, ask the host for an IDR, and only resume
 * at that IDR. Triple-buffered source frames retain only the latest picture. */
#define QUEUE_CAP 4u
#define SOURCE_PIXELS (848u*480u)
typedef struct {
    size_t size;
    unsigned epoch;
    u64 received;
    uint32_t host_age;
    uint8_t data[NAL_CAP];
} VideoSlot;
typedef struct {
    u16 pixels[SOURCE_PIXELS];
    unsigned w,h,stride;
    u64 received;
    uint32_t host_age;
} SourceFrame;
typedef struct {
    dl_sps last;
    unsigned decoded,errors,sps_count,idr;
    Result status;
    bool active,fatal;
} DecodeStats;
typedef struct {
    VideoSlot queue[QUEUE_CAP];
    SourceFrame frames[3];
    atomic_uint head,tail,epoch,dropped;
    atomic_bool stop,failed;
    LightLock lock;
    DecodeStats stats;
    unsigned read_slot,ready_slot,write_slot,generation,seen;
    atomic_bool waiting_idr;
    Thread thread;
    int core;
} Pipeline;
static void decode_worker(void *arg){
    Pipeline *p=arg;
    Decoder d={0};dl_sps last={0};unsigned sps_count=0,idr=0;
    while(!atomic_load(&p->stop)){
        unsigned t=atomic_load_explicit(&p->tail,memory_order_relaxed);
        if(t==atomic_load_explicit(&p->head,memory_order_acquire)){
            svcSleepThread(1000000);continue;
        }
        VideoSlot *v=&p->queue[t%QUEUE_CAP];
        unsigned epoch=atomic_load(&p->epoch);
        if(v->epoch!=epoch||d.fatal){
            atomic_fetch_add(&p->dropped,1);
        }else{
            unsigned before=d.shown;
            decode_packet(&d,v->data,v->size,true,&last,&sps_count,&idr);
            if(d.shown!=before&&d.pixels<=SOURCE_PIXELS&&d.out&&
                v->epoch==atomic_load(&p->epoch)&&!atomic_load(&p->stop)){
                SourceFrame *frame=&p->frames[p->write_slot];
                memcpy(frame->pixels,d.out,d.bytes);
                frame->w=d.sps.width;frame->h=d.sps.height;frame->stride=d.sps.coded_width;
                frame->received=v->received;frame->host_age=v->host_age;
                LightLock_Lock(&p->lock);
                unsigned tmp=p->ready_slot;p->ready_slot=p->write_slot;p->write_slot=tmp;
                ++p->generation;
                LightLock_Unlock(&p->lock);
            }
            LightLock_Lock(&p->lock);
            p->stats=(DecodeStats){last,d.shown,d.errors,sps_count,idr,d.last,d.active,d.fatal};
            LightLock_Unlock(&p->lock);
            if(d.fatal)atomic_store(&p->failed,true);
        }
        atomic_store_explicit(&p->tail,t+1,memory_order_release);
    }
    /* The same worker owns every native MVD call, including cleanup. */
    close_decoder(&d);
}
static Pipeline *pipeline_start(void){
    Pipeline *p=calloc(1,sizeof(*p));
    if(!p)return NULL;
    atomic_init(&p->head,0);atomic_init(&p->tail,0);atomic_init(&p->epoch,0);
    atomic_init(&p->dropped,0);atomic_init(&p->stop,false);atomic_init(&p->failed,false);
    LightLock_Init(&p->lock);
    p->read_slot=0;p->ready_slot=1;p->write_slot=2;atomic_init(&p->waiting_idr,true);
    s32 priority=0x30;
    svcGetThreadPriority(&priority,CUR_THREAD_HANDLE);
    p->core=2;
    p->thread=threadCreate(decode_worker,p,64u*1024u,priority,2,false);
    if(!p->thread){
        p->core=0;
        p->thread=threadCreate(decode_worker,p,64u*1024u,priority,0,false);
    }
    if(!p->thread){free(p);return NULL;}
    return p;
}
static void pipeline_stop(Pipeline *p){
    if(!p)return;
    atomic_store(&p->stop,true);
    threadJoin(p->thread,UINT64_MAX);
    threadFree(p->thread);
    free(p);
}
static bool picture_is_idr(const uint8_t *data,size_t size){
    size_t pos=0;dl_nal n;
    while(dl_next_nal(data,size,&pos,&n))if(n.type==5)return true;
    return false;
}
static void pipeline_push(Pipeline *p,const dl_sft_packet *h,const uint8_t *data,u64 arrived){
    if(atomic_load(&p->failed))return;
    unsigned head=atomic_load_explicit(&p->head,memory_order_relaxed);
    unsigned tail=atomic_load_explicit(&p->tail,memory_order_acquire);
    if(head-tail>=QUEUE_CAP){
        if(!p->waiting_idr){p->waiting_idr=true;atomic_fetch_add(&p->epoch,1);}
        atomic_fetch_add(&p->dropped,1);return;
    }
    if(p->waiting_idr&&!picture_is_idr(data,h->length)){
        atomic_fetch_add(&p->dropped,1);return;
    }
    VideoSlot *v=&p->queue[head%QUEUE_CAP];
    v->size=h->length;v->epoch=atomic_load(&p->epoch);v->received=arrived;v->host_age=h->age_us;
    memcpy(v->data,data,h->length);
    p->waiting_idr=false;
    atomic_store_explicit(&p->head,head+1,memory_order_release);
}
static SourceFrame *pipeline_latest(Pipeline *p,bool *fresh){
    LightLock_Lock(&p->lock);
    *fresh=p->seen!=p->generation;
    if(*fresh){
        unsigned tmp=p->read_slot;p->read_slot=p->ready_slot;p->ready_slot=tmp;
        p->seen=p->generation;
    }
    bool have=p->seen!=0;
    LightLock_Unlock(&p->lock);
    return have?&p->frames[p->read_slot]:NULL;
}
static DecodeStats pipeline_stats(Pipeline *p){
    LightLock_Lock(&p->lock);DecodeStats s=p->stats;LightLock_Unlock(&p->lock);return s;
}
static char notice[49]="";
static bool ip_saved=false;
static bool keyboard(void){
    SwkbdState kb;swkbdInit(&kb,SWKBD_TYPE_WESTERN,2,15);
    swkbdSetHintText(&kb,"Switch host IPv4");swkbdSetInitialText(&kb,ip);
    swkbdSetButton(&kb,SWKBD_BUTTON_LEFT,"Cancel",false);
    swkbdSetButton(&kb,SWKBD_BUTTON_RIGHT,"Connect",true);
    char candidate[16]={0};
    if(swkbdInputText(&kb,candidate,sizeof candidate)!=SWKBD_BUTTON_RIGHT)return false;
    if(!host_valid(candidate)){snprintf(notice,sizeof notice,"INVALID IPV4 ADDRESS");return false;}
    memcpy(ip,candidate,strlen(candidate)+1);
    ip_saved=host_write(ip);
    snprintf(notice,sizeof notice,"%s",ip_saved?"ADDRESS SAVED":"SD SAVE FAILED / USING SESSION IP");
    return true;
}
typedef struct {int32_t lx,ly,rx,ry;uint64_t buttons;} Pad;
static Pad read_pad(u32 held,uint64_t extra){
    Pad p={0};p.buttons=extra;
    const u32 keys[]={KEY_A,KEY_B,KEY_X,KEY_Y,KEY_L,KEY_R,KEY_ZL,KEY_ZR,KEY_START,KEY_SELECT,KEY_DLEFT,KEY_DUP,KEY_DRIGHT,KEY_DDOWN};
    const unsigned bits[]={0,1,2,3,6,7,8,9,10,11,12,13,14,15};
    for(unsigned i=0;i<sizeof(keys)/sizeof(*keys);i++)if(held&keys[i])p.buttons|=UINT64_C(1)<<bits[i];
    circlePosition left={0},right={0};hidCircleRead(&left);hidCstickRead(&right);
    p.lx=dl_axis(left.dx,24);p.ly=dl_axis(left.dy,24);
    p.rx=dl_axis(right.dx,30);p.ry=dl_axis(right.dy,30);
    return p;
}
static bool pad_equal(Pad a,Pad b){
    return a.buttons==b.buttons&&a.lx==b.lx&&a.ly==b.ly&&a.rx==b.rx&&a.ry==b.ry;
}
static int send_pad(int fd,bool active,Pad p){
    uint8_t msg[32];dl_sft_pad(msg,active,p.buttons,p.lx,p.ly,p.rx,p.ry);
    /* A partially sent command is fatal, never retry it as a new command. */
    return dl_io(fd,msg,sizeof msg,true,120);
}
typedef struct {
    int fd;
    Pipeline *pipeline;
    atomic_bool stop,failed,takes_pad,muted,audio_ready;
    atomic_uint video,audio,audio_drops,audio_underruns,packets;
    Thread thread;
} Receiver;
static void receive_worker(void *arg){
    Receiver *r=arg;
    uint8_t *packet=malloc(DL_SFT_CAP);
    AudioPCM audio={0};
    if(!packet){atomic_store(&r->failed,true);return;}
    if(r->pipeline)audio_start(&audio);
    atomic_store(&r->audio_ready,audio.ready);
    while(!atomic_load(&r->stop)){
        dl_sft_packet h;
        int rc=dl_sft_read(r->fd,&h,packet,DL_SFT_CAP);
        if(rc<0){if(!atomic_load(&r->stop))atomic_store(&r->failed,true);break;}
        atomic_fetch_add(&r->packets,1);
        if(!(h.flags&DL_SFT_AUDIO)||(h.flags&DL_SFT_STATUS))
            atomic_store(&r->takes_pad,(h.flags&DL_SFT_INPUT)!=0);
        if(h.flags&DL_SFT_STATUS)continue;
        if(h.flags&DL_SFT_AUDIO){
            /* Reports are not PCM. The parser validates real audio geometry. */
            if((h.flags&~DL_SFT_INPUT)!=DL_SFT_AUDIO)continue;
            atomic_fetch_add(&r->audio,1);
            audio_mute(&audio,atomic_load(&r->muted));
            audio_push(&audio,packet,h.length);
            atomic_store(&r->audio_drops,audio.dropped);
            atomic_store(&r->audio_underruns,audio.underruns);
        }else if(h.flags&DL_SFT_VIDEO){
            atomic_fetch_add(&r->video,1);
            if(r->pipeline)pipeline_push(r->pipeline,&h,packet,osGetTime());
        }
    }
    audio_stop(&audio);
    free(packet);
}
static bool receiver_start(Receiver *r,int fd,Pipeline *p){
    memset(r,0,sizeof(*r));r->fd=fd;r->pipeline=p;
    atomic_init(&r->stop,false);atomic_init(&r->failed,false);atomic_init(&r->takes_pad,false);
    atomic_init(&r->muted,false);atomic_init(&r->audio_ready,false);
    atomic_init(&r->video,0);atomic_init(&r->audio,0);atomic_init(&r->packets,0);atomic_init(&r->audio_drops,0);atomic_init(&r->audio_underruns,0);
    s32 priority=0x30;svcGetThreadPriority(&priority,CUR_THREAD_HANDLE);
    if(priority>0x18)r->thread=threadCreate(receive_worker,r,96u*1024u,priority-1,2,false);
    if(!r->thread)r->thread=threadCreate(receive_worker,r,96u*1024u,priority,2,false);
    if(!r->thread)r->thread=threadCreate(receive_worker,r,96u*1024u,priority,0,false);
    return r->thread!=NULL;
}
static void receiver_stop(Receiver *r){
    atomic_store(&r->stop,true);
    shutdown(r->fd,SHUT_RDWR); /* wake a blocked read before joining */
    threadJoin(r->thread,UINT64_MAX);threadFree(r->thread);
}
static void run(bool decode,bool control){
    menu_bottom(DL_APP_VERSION,ip,"CONNECTING...");
    int fd=dl_connect_port(ip,DL_SFT_PORT);
    if(fd<0){snprintf(notice,sizeof notice,"CONNECT FAILED %d",errno);return;}
    if(!ip_saved)ip_saved=host_write(ip);
    Pipeline *p=decode?pipeline_start():NULL;
    if(decode&&!p){snprintf(notice,sizeof notice,"DECODER UNAVAILABLE");close(fd);return;}
    Receiver r;
    if(!receiver_start(&r,fd,p)){snprintf(notice,sizeof notice,"RECEIVER UNAVAILABLE");pipeline_stop(p);close(fd);return;}
    if(dl_sft_keyframe(fd)<0){receiver_stop(&r);close(fd);pipeline_stop(p);snprintf(notice,sizeof notice,"KEYFRAME FAILED");return;}
    clear_top();
    unsigned presented=0,prev_shown=0,fps=0,render_ms=0,client_ms=0,host_ms=0;
    bool pad_active=false,redraw=false,muted=false,details=false;
    Pad previous={0};uint64_t previous_extra=0;
    u64 start=osGetTime(),last_ui=0,last_fps=start,last_input=0,last_key=start,last_frame=0;
    bool disconnected=false;
    while(aptMainLoop()){
        hidScanInput();u32 held=hidKeysHeld(),down=hidKeysDown();uint64_t extra=0;
        if((held&(KEY_START|KEY_SELECT))==(KEY_START|KEY_SELECT)||(!decode&&(down&KEY_B)))break;
        if(held&KEY_TOUCH){
            touchPosition t;hidTouchRead(&t);
            if(t.py>=194){
                if(down&KEY_TOUCH){
                    if(t.px>=244)break;
                    if(t.px<80){muted=!muted;atomic_store(&r.muted,muted);}
                    else if(t.px<160)smooth=!smooth;
                    else {zoom=!zoom;pan_x=160;pan_y=72;}
                    redraw=true;last_ui=0;
                }
            }else if(t.py>=144){
                static const unsigned bits[]={4,5,18,19};
                unsigned button=t.px/80u;
                if(button<4)extra=UINT64_C(1)<<bits[button];
            }else if(t.py>=44 && zoom&&decode){
                pan_x=t.px;pan_y=(t.py-44u)*144u/100u;redraw=true;
            }else if(down&KEY_TOUCH){details=!details;last_ui=0;}
        }
        if(atomic_load(&r.failed)||(p&&atomic_load(&p->failed))){disconnected=true;break;}
        u64 now=osGetTime();
        Pad pad=read_pad(held&~KEY_TOUCH,extra);
        bool takes_pad=atomic_load(&r.takes_pad);
        /* Every stick change (including release) is sent as soon as observed.
         * No dependence on arrival of the next video/audio packet. */
        if(control&&takes_pad&&(!pad_active||!pad_equal(pad,previous)||now-last_input>=25)){
            if(send_pad(fd,true,pad)<0){disconnected=true;break;}
            pad_active=true;last_input=now;previous=pad;
        }else if(pad_active&&!takes_pad){
            if(send_pad(fd,false,(Pad){0})<0){disconnected=true;break;}
            pad_active=false;previous=(Pad){0};
        }
        if(p&&atomic_load(&p->waiting_idr)&&now-last_key>=500){
            if(dl_sft_keyframe(fd)<0){disconnected=true;break;}
            last_key=now;
        }
        bool drawn=false;
        if(p){
            bool fresh=false;SourceFrame *fr=pipeline_latest(p,&fresh);
            if(fr&&(fresh||redraw)){
                u64 begun=osGetTime();
                if(draw(fr->pixels,fr->w,fr->h,fr->stride)){
                    drawn=true;if(fresh){presented++;last_frame=osGetTime();}
                    render_ms=(unsigned)(osGetTime()-begun);
                    client_ms=(unsigned)(osGetTime()-fr->received);
                    host_ms=fr->host_age/1000u;
                }
                redraw=false;
            }
        }
        now=osGetTime();
        if(now-last_fps>=1000){
            fps=(unsigned)((presented-prev_shown)*1000ull/(now-last_fps));
            prev_shown=presented;last_fps=now;
        }
        if(!last_ui||now-last_ui>=250||extra!=previous_extra){
            unsigned depth=p?atomic_load(&p->head)-atomic_load(&p->tail):0;
            unsigned drops=p?atomic_load(&p->dropped):0;
            stream_panel(ip,fps,host_ms,client_ms,render_ms,depth,drops,pad_active,
                atomic_load(&r.audio_ready)&&atomic_load(&r.audio)>0,muted,!smooth,zoom,details,extra,
                pad.lx/1024,pad.ly/1024,pad.rx/1024,pad.ry/1024,atomic_load(&r.audio_underruns),atomic_load(&r.audio_drops),
                host_ms>=1500u||(last_frame?now-last_frame>=1500u:now-start>=1500u));
            previous_extra=extra;
            last_ui=now;
        }
        if(!decode&&now-start>30000)break;
        if(!drawn)gspWaitForVBlank();
    }
    if(pad_active)(void)send_pad(fd,false,(Pad){0});
    receiver_stop(&r);close(fd);pipeline_stop(p);
    if(disconnected)snprintf(notice,sizeof notice,"STREAM LOST / RECONNECT");
    else if(!decode)snprintf(notice,sizeof notice,"PROBE: V %u / A %u",atomic_load(&r.video),atomic_load(&r.audio));
    else snprintf(notice,sizeof notice,"%s",ip_saved?"READY / SAVED HOST":"SD SAVE FAILED / SESSION ONLY");
}
int main(void){
    gfxInit(GSP_RGB565_OES,GSP_RGB565_OES,false);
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
#ifdef DL_CIA
    if(dl_update(false)){socExit();free(mem);gfxExit();return 0;}
    consoleClear();
#endif
    ip_saved=host_read(ip);
    if(ip_saved)snprintf(notice,sizeof notice,"SAVED HOST / PRESS A");
    menu_top();menu_bottom(DL_APP_VERSION,ip,notice);
    while(aptMainLoop()){
        hidScanInput();u32 down=hidKeysDown();
        if(down&KEY_START)break;
        if(down&KEY_TOUCH){
            touchPosition t;hidTouchRead(&t);
            if(t.py>=76&&t.py<120)down|=KEY_A;
            else if(t.py>=128&&t.py<162)down|=t.px<160?KEY_Y:KEY_X;
            else if(t.py>=169&&t.py<201)down|=KEY_SELECT;
        }
#ifdef DL_CIA
        if(down&KEY_SELECT){
            consoleInit(GFX_BOTTOM,NULL);
            if(dl_update(true))break;
            menu_bottom(DL_APP_VERSION,ip,notice);continue;
        }
#endif
        if(down&(KEY_A|KEY_Y|KEY_X)){
            bool edit=(down&KEY_Y)||!ip[0];
            if(edit){
                if(!keyboard()){menu_bottom(DL_APP_VERSION,ip,notice);continue;}
                if(down&KEY_Y){menu_bottom(DL_APP_VERSION,ip,notice);continue;}
            }
            run(!(down&KEY_X),!(down&KEY_X));
            menu_top();menu_bottom(DL_APP_VERSION,ip,notice);
        }
        gspWaitForVBlank();
    }
    socExit();free(mem);gfxExit();return 0;
}

