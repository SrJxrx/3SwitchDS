#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <unistd.h>
#include "link.h"
#include "dvr_probe.h"
#define SOC_SIZE 0x100000
static uint8_t pixels[DL_BYTES];
static char ip[16]="";
static bool keyboard(void){SwkbdState kb;swkbdInit(&kb,SWKBD_TYPE_WESTERN,2,15);swkbdSetHintText(&kb,"Switch IPv4 (e.g. 192.168.1.10)");swkbdSetInitialText(&kb,ip);swkbdSetButton(&kb,SWKBD_BUTTON_LEFT,"Cancel",false);swkbdSetButton(&kb,SWKBD_BUTTON_RIGHT,"Connect",true);return swkbdInputText(&kb,ip,sizeof ip)==SWKBD_BUTTON_RIGHT;}
static uint32_t buttons(void){u32 k=hidKeysHeld();uint32_t b=0;if(k&(KEY_DUP|KEY_CPAD_UP))b|=DL_UP;if(k&(KEY_DDOWN|KEY_CPAD_DOWN))b|=DL_DOWN;if(k&(KEY_DLEFT|KEY_CPAD_LEFT))b|=DL_LEFT;if(k&(KEY_DRIGHT|KEY_CPAD_RIGHT))b|=DL_RIGHT;if(k&KEY_A)b|=DL_A;if(k&KEY_B)b|=DL_B;return b;}
static void draw(void){u16 h,w;u8 *fb=gfxGetFramebuffer(GFX_TOP,GFX_LEFT,&h,&w);if(!fb||w!=400||h!=240)return;memset(fb,0,(size_t)w*h*3);for(unsigned y=0;y<225;y++)for(unsigned x=0;x<400;x++){size_t j=2*((y*DL_H/225)*DL_W+x*DL_W/400);uint16_t v=(uint16_t)(pixels[j]|pixels[j+1]<<8);unsigned r=(v>>11)&31,g=(v>>5)&63,b=v&31;size_t p=3*((size_t)x*h+(h-1-(y+7)));fb[p]=(uint8_t)((b<<3)|(b>>2));fb[p+1]=(uint8_t)((g<<2)|(g>>4));fb[p+2]=(uint8_t)((r<<3)|(r>>2));}}
static void present(void){gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();}
int main(void){gfxInitDefault();gfxSetScreenFormat(GFX_TOP,GSP_BGR8_OES);consoleInit(GFX_BOTTOM,NULL);u32 *mem=memalign(0x1000,SOC_SIZE);int fd=-1;bool running=true;Result rc=mem?socInit(mem,SOC_SIZE):-1;
if(R_FAILED(rc)){printf("SOC init error %08lx\n",(unsigned long)rc);while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;present();}free(mem);gfxExit();return 1;}
printf("DualLink v0.2 - New 3DS\nA: connect demo / retry\nX: SysDVR video probe\nSTART: exit\n");while(running&&aptMainLoop()){hidScanInput();u32 down=hidKeysDown();if(down&KEY_START)break;if((down&KEY_X)&&keyboard()){dl_probe(ip);printf("A: demo / X: probe / START: exit\n");}if(down&KEY_A){if(keyboard()){fd=dl_connect(ip);if(fd<0)printf("Connect failed. Press A to retry.\n");else{printf("Connected to %s\nD-pad / Circle Pad: move\nA/B: colors\nSELECT: disconnect\nSTART: exit\n",ip);uint32_t seq=0;while(aptMainLoop()){hidScanInput();down=hidKeysDown();if(down&KEY_START){running=false;break;}if(down&KEY_SELECT)break;u64 tick=osGetTime();if(dl_exchange(fd,++seq,buttons(),pixels)<0){printf("Connection lost.\n");break;}draw();present();u64 elapsed=osGetTime()-tick;if(elapsed<100)svcSleepThread((100-elapsed)*1000000LL);}close(fd);fd=-1;if(running)printf("Disconnected. A: retry\n");}}}present();}if(fd>=0)close(fd);socExit();free(mem);gfxExit();return 0;}
