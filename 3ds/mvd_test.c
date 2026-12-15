#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include "fixture.h"
#include "h264.h"
#define W 400u
#define H 224u
#define CAP 65536u
#define OUT_BYTES (W*H*2)
static u8 *input;
static u16 *image;
static void *input_alloc,*image_alloc;
static void *mvd_address(void *p){
    if(!p||((uintptr_t)p&0xf0000000u)==0x30000000u)return p;
    return osConvertOldLINEARMemToNew(p);
}
static void present(void){gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();}
static void draw(void){
    u16 height,width;u8 *fb=gfxGetFramebuffer(GFX_TOP,GFX_LEFT,&height,&width);
    if(!fb||height!=240||width!=400)return;
    memset(fb,0,3u*height*width);
    for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){
        unsigned c=image[y*W+x],r=(c>>11)&31,g=(c>>5)&63,b=c&31;
        size_t p=3u*(x*height+height-1-(y+8));
        fb[p]=(b<<3)|(b>>2);fb[p+1]=(g<<2)|(g>>4);fb[p+2]=(r<<3)|(r>>2);
    }
    present();
}
static bool changed(void){
    for(size_t i=0;i<W*H;i++)if(image[i]!=0x5aa5)return true;
    return false;
}
static void run(void){
    dl_nal nal;dl_sps s;size_t pos=0;bool valid=false;
    while(dl_next_nal(dl_mvd_fixture,sizeof dl_mvd_fixture,&pos,&nal)){
        if(nal.type==7){valid=dl_parse_sps(nal.data,nal.size,&s);
            if(!valid||s.width!=W||s.height!=H||s.coded_width!=W||s.coded_height!=H||s.profile!=66||s.chroma!=1||s.bit_depth!=8||!s.progressive||s.refs>1){printf("Unexpected fixture SPS.\n");return;}break;}
    }
    if(!valid){printf("No SPS.\n");return;}
    printf("H264 %ux%u, profile %u L%u\n",s.width,s.height,s.profile,s.level);
    bool is_new=false;Result r=APT_CheckNew3DS(&is_new);
    if(R_FAILED(r)||!is_new){printf("Requires New 3DS.\n");return;}
    input_alloc=linearMemAlign(CAP+64,128);image_alloc=linearMemAlign(OUT_BYTES,128);
    input=mvd_address(input_alloc);image=mvd_address(image_alloc);
    bool active=false;
    if(!input||!image||!osConvertVirtToPhys(input)||!osConvertVirtToPhys(image)){printf("Linear allocation/address failed.\n");goto done;}
    MVDSTD_CalculateWorkBufSizeConfig buf={0};
    buf.level.enable=true;buf.level.flag=MVD_CALC_WITH_LEVEL_FLAG_ENABLE_CALC|MVD_CALC_WITH_LEVEL_FLAG_ENABLE_EXTRA_OP|MVD_CALC_WITH_LEVEL_FLAG_UNK;
    buf.level.level=MVD_H264_LEVEL_3_0;buf.width=W;buf.height=H;u32 size=0;
    r=mvdstdCalculateBufferSize(&buf,&size);printf("Workbuf: %08lx %lu bytes\n",(unsigned long)r,(unsigned long)size);
    if(r||!size||size>16u*1024*1024)goto done;
    r=mvdstdInit(MVDMODE_VIDEOPROCESSING,MVD_INPUT_H264,MVD_OUTPUT_BGR565,size,NULL);
    printf("Init: %08lx\n",(unsigned long)r);if(r)goto done;active=true;
    MVDSTD_Config config;mvdstdGenerateDefaultConfig(&config,W,H,W,H,NULL,(u32*)image,NULL);
    r=MVDSTD_SetConfig(&config);printf("Config: %08lx\n",(unsigned long)r);
    if(r!=MVD_STATUS_OK&&r!=0)goto done;
    pos=0;unsigned frames=0,attempts=0;
    while(dl_next_nal(dl_mvd_fixture,sizeof dl_mvd_fixture,&pos,&nal)&&aptMainLoop()){
        hidScanInput();if(hidKeysDown()&KEY_B)break;
        if(nal.type!=7&&nal.type!=8&&nal.type!=5)continue; // fixture consists of IDR pictures
        if(nal.size>CAP-3)break;
        input[0]=input[1]=0;input[2]=1;memcpy(input+3,nal.data,nal.size);memset(input+3+nal.size,0,64);
        if(R_FAILED(GSPGPU_FlushDataCache(input,nal.size+67)))break;
        if(nal.type==5){for(size_t i=0;i<W*H;i++)image[i]=0x5aa5;if(R_FAILED(GSPGPU_FlushDataCache(image,OUT_BYTES)))break;}
        r=mvdstdProcessVideoFrame(input,nal.size+3,0,NULL);
        printf("NAL %u: %08lx\n",nal.type,(unsigned long)r);
        if(!MVD_CHECKNALUPROC_SUCCESS(r))break;
        if(nal.type!=5)continue;
        attempts++;
        // A valid decoder status is not proof of a pixel write. Invalidate and inspect.
        if(R_FAILED(GSPGPU_InvalidateDataCache(image,OUT_BYTES)))break;
        bool rendered=changed();
        if(!rendered){
            for(unsigned poll=0;poll<80;poll++){
                r=mvdstdRenderVideoFrame(&config,false);
                if(R_FAILED(GSPGPU_InvalidateDataCache(image,OUT_BYTES)))break;
                if(changed()){rendered=true;break;}
                if(r!=MVD_STATUS_BUSY)break;
                svcSleepThread(2000000);
            }
        }
        if(rendered){frames++;draw();svcSleepThread(120000000);}
        else printf("No output: %08lx\n",(unsigned long)r);
    }
    printf("Pixels changed: %u/%u IDRs\n",frames,attempts);
    if(frames>0)printf("Inspect color bars on top.\n");
    else printf("No image confirmed.\n");
done:
    if(active)mvdstdExit();
    if(input_alloc)linearFree(input_alloc);
    if(image_alloc)linearFree(image_alloc);
    input_alloc=image_alloc=NULL;input=NULL;image=NULL;
}
int main(void){
    gfxInitDefault();gfxSetScreenFormat(GFX_TOP,GSP_BGR8_OES);gfxSetDoubleBuffering(GFX_TOP,false);
    consoleInit(GFX_BOTTOM,NULL);printf("DualLink MVD diagnostic\nA: run local H264 test\nSTART: exit\n");
    while(aptMainLoop()){hidScanInput();u32 down=hidKeysDown();if(down&KEY_START)break;if(down&KEY_A){consoleClear();run();printf("A: retry / START: exit\n");}present();}
    gfxExit();return 0;
}
