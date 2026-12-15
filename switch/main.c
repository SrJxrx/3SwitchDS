#include <switch.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <unistd.h>
#include "link.h"
static uint8_t frame[DL_BYTES];
int main(void){
    consoleInit(NULL);
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad;padInitializeDefault(&pad);
    Result rc=socketInitializeDefault();
    if(R_FAILED(rc)){printf("Socket init failed: 0x%08x\n",(unsigned)rc);while(appletMainLoop()){padUpdate(&pad);if(padGetButtonsDown(&pad)&HidNpadButton_Plus)break;consoleUpdate(NULL);}consoleExit(NULL);return 1;}
    int listener=dl_listen(),client=-1;
    if(listener<0)printf("Cannot listen on TCP %d\n",DL_PORT);
    else {struct in_addr ip={.s_addr=(in_addr_t)gethostid()};printf("DualLink v0.2 - Switch demo server\nSwitch IPv4: %s\nTCP %d\nConnect in New 3DS client.\n+ exits.\nNo system module or game capture.\n",inet_ntoa(ip),DL_PORT);}
    dl_scene scene={DL_W/2,DL_H/2,0};unsigned count=0;
    while(appletMainLoop()){
        padUpdate(&pad);if(padGetButtonsDown(&pad)&HidNpadButton_Plus)break;
        if(listener>=0&&client<0){client=dl_accept(listener);if(client>=0){scene=(dl_scene){DL_W/2,DL_H/2,0};count=0;printf("\n3DS connected\n");}}
        if(client>=0){if(dl_serve_one(client,&scene,frame)<0){close(client);client=-1;printf("\nDisconnected\n");}else{count++;printf("\rFrames: %u | X: %d Y: %d | Color: %u    ",count,scene.x,scene.y,scene.color);}}
        consoleUpdate(NULL);
    }
    if(client>=0)close(client);if(listener>=0)close(listener);socketExit();consoleExit(NULL);return 0;
}
