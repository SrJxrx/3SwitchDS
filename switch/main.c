#include <switch.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include "link.h"
#include "diaglog.h"
#define LOG "sdmc:/switch/duallink-host.log"
static uint8_t frame[DL_BYTES];

int main(void) {
    diag_begin(LOG);
    diag_log(LOG,"main entered");
    consoleInit(NULL);
    diag_log(LOG,"consoleInit returned");
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    diag_log(LOG,"pad ready; applet type %d", (int)appletGetAppletType());

    printf("DualLink Host 0.2.1\n\n");
    printf("Boot OK. Network NOT initialized yet.\n");
    printf("Applet type: %d\n", (int)appletGetAppletType());
    printf("A: start network   +: exit\n");
    consoleUpdate(NULL);
    diag_log(LOG,"first consoleUpdate returned; waiting for A");

    bool sockets_ready=false;
    bool start_attempted=false;
    bool stop_requested=false;
    int listener=-1,client=-1;
    dl_scene scene={DL_W/2,DL_H/2,0};
    unsigned count=0;

    while(appletMainLoop()) {
        padUpdate(&pad);
        u64 down=padGetButtonsDown(&pad);
        if(down&HidNpadButton_Plus){stop_requested=true;break;}
        if (!start_attempted && (down&HidNpadButton_A)) {
            start_attempted=true;
            printf("\n[1] Starting BSD network service...\n");
            consoleUpdate(NULL);
            diag_log(LOG,"begin socketInitialize (one BSD session)");
            SocketInitConfig cfg=*socketGetDefaultInitConfig();
            cfg.num_bsd_sessions=1;
            cfg.sb_efficiency=1;
            cfg.tcp_tx_buf_max_size=0;
            cfg.tcp_rx_buf_max_size=0;
            Result rc=socketInitialize(&cfg);
            diag_log(LOG,"socketInitialize result 0x%08x",(unsigned)rc);
            if(R_FAILED(rc)) {
                printf("Socket init failed: 0x%08x\n",(unsigned)rc);
                printf("Restart app to retry. + exits.\n");
            } else {
                sockets_ready=true;
                printf("[2] BSD initialized. Creating TCP listener...\n");
                consoleUpdate(NULL);
                diag_log(LOG,"begin dl_listen");
                listener=dl_listen();
                int last_errno=errno;
                Result bsd_result=socketGetLastResult();
                diag_log(LOG,"dl_listen fd=%d errno=%d bsd=0x%08x",listener,last_errno,(unsigned)bsd_result);
                if(listener<0) {
                    printf("Listen failed: errno=%d, bsd=0x%08x\n",last_errno,(unsigned)bsd_result);
                    printf("Restart app to retry. + exits.\n");
                } else {
                    printf("[3] Listening on TCP %d. Reading IP...\n",DL_PORT);
                    consoleUpdate(NULL);
                    diag_log(LOG,"begin gethostid");
                    struct in_addr ip={.s_addr=(in_addr_t)gethostid()};
                    diag_log(LOG,"gethostid returned");
                    char address[INET_ADDRSTRLEN];
                    const char *p=inet_ntop(AF_INET,&ip,address,sizeof address);
                    printf("Switch IPv4: %s\n",p?p:"Unavailable");
                    printf("Connect with DualLinkClient on New 3DS.\n");
                    printf("This is a demo, not game capture.\n");
                    diag_log(LOG,"ready; TCP %d",DL_PORT);
                }
            }
        }
        if(listener>=0&&client<0) {
            client=dl_accept(listener);
            if(client>=0) {
                scene=(dl_scene){DL_W/2,DL_H/2,0};
                count=0;
                printf("\n3DS connected\n");
                diag_log(LOG,"3DS connected");
            }
        }
        if(client>=0) {
            if(dl_serve_one(client,&scene,frame)<0) {
                close(client);
                client=-1;
                printf("\nDisconnected\n");
                diag_log(LOG,"client disconnected");
            } else {
                count++;
                printf("\rFrames: %u | X: %d Y: %d | Color: %u    ",count,scene.x,scene.y,scene.color);
            }
        }
        consoleUpdate(NULL);
    }
    diag_log(LOG,"main loop ended; plus=%d",(int)stop_requested);
    if(client>=0) close(client);
    if(listener>=0) close(listener);
    if(sockets_ready) socketExit();
    consoleExit(NULL);
    return 0;
}
