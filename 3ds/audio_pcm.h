#ifndef DL_AUDIO_PCM_H
#define DL_AUDIO_PCM_H
#include <3ds.h>
#include <string.h>
#define AUDIO_FRAMES 960u
#define AUDIO_BYTES (AUDIO_FRAMES*4u)
#define AUDIO_SLOTS 4u
typedef struct {
    ndspWaveBuf wave[AUDIO_SLOTS];
    u8 *mem;
    u8 pending[AUDIO_BYTES];
    size_t used;
    bool ready,muted;
    unsigned dropped;
    Result result;
} AudioPCM;
/* Stereo signed 16-bit little endian PCM from SFTR, at 48 kHz.
 * Fixed 20 ms aligned buffers. Never wait for audio while receiving video. */
static void audio_start(AudioPCM *a) {
    memset(a,0,sizeof(*a));
    a->result=ndspInit();
    if(R_FAILED(a->result))return;
    a->mem=linearMemAlign(AUDIO_SLOTS*AUDIO_BYTES,128);
    if(!a->mem){a->result=-1;ndspExit();return;}
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0,NDSP_INTERP_LINEAR);
    ndspChnSetRate(0,48000.0f);
    ndspChnSetFormat(0,NDSP_FORMAT_STEREO_PCM16);
    float mix[12]={1.0f,1.0f};
    ndspChnSetMix(0,mix);
    for(unsigned i=0;i<AUDIO_SLOTS;i++){
        a->wave[i].data_vaddr=a->mem+i*AUDIO_BYTES;
        a->wave[i].nsamples=AUDIO_FRAMES;
    }
    a->ready=true;
}
static void audio_mute(AudioPCM *a,bool mute) {
    if(!a->ready || a->muted==mute)return;
    a->muted=mute;a->used=0;
    if(mute)ndspChnWaveBufClear(0);
}
static void audio_push(AudioPCM *a,const u8 *data,size_t n) {
    if(!a->ready||a->muted)return;
    while(n){
        size_t part=AUDIO_BYTES-a->used;
        if(part>n)part=n;
        memcpy(a->pending+a->used,data,part);
        a->used+=part;data+=part;n-=part;
        if(a->used!=AUDIO_BYTES)continue;
        unsigned i;
        for(i=0;i<AUDIO_SLOTS;i++){
            if(a->wave[i].status==NDSP_WBUF_FREE||a->wave[i].status==NDSP_WBUF_DONE)break;
        }
        if(i<AUDIO_SLOTS){
            u8 *dst=a->mem+i*AUDIO_BYTES;
            memcpy(dst,a->pending,AUDIO_BYTES);
            DSP_FlushDataCache(dst,AUDIO_BYTES);
            ndspChnWaveBufAdd(0,&a->wave[i]);
        }else a->dropped++;
        a->used=0;
    }
}
static void audio_stop(AudioPCM *a) {
    if(!a->ready)return;
    ndspChnWaveBufClear(0);
    ndspExit();
    linearFree(a->mem);
    a->ready=false;
}
#endif
