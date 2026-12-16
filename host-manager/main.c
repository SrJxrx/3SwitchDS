/* SPDX-License-Identifier: GPL-2.0-only
 * Original 3SwitchDS Host manager. The background host exposes the v4
 * Frame Tap control ABI under the independent 3swds service name.
 */
#include <switch.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ui.h"
#include "updater.h"
#define HOST_TID 0x4200000000035D50ull
#define HELPER_TID 0x4200000000035D51ull
#define ORIGINAL_TID 0x0100000000000C20ull
#define ORIGINAL_HELPER_TID 0x0100000000000C21ull
#define BOOT_FLAG "sdmc:/atmosphere/contents/4200000000035D51/flags/boot2.flag"
#define OLD_FLAG "sdmc:/atmosphere/contents/0100000000000C21/flags/boot2.flag"
#define OLD_HOST_FLAG "sdmc:/atmosphere/contents/0100000000000C20/flags/boot2.flag"
#define CFG "sdmc:/config/3switchds"
#define OFF CFG "/stream-off"
#define HOST_NSP "sdmc:/atmosphere/contents/4200000000035D50/exefs.nsp"
#define HELPER_NSP "sdmc:/atmosphere/contents/4200000000035D51/exefs.nsp"

typedef struct {
    u32 version,state,enabled,width,height,fps_x10,game_fps_x10,sessions;
    u32 shot_enabled,shots,shot_fails,reserved;
    u64 app_tid;
    u32 app_excluded,reserved3;
} StreamStatus;
_Static_assert(sizeof(StreamStatus)==64,"control ABI");

static bool has_file(const char *p){struct stat st;return stat(p,&st)==0;}
static bool touch(const char *p){FILE *f=fopen(p,"ab");return f&&fclose(f)==0;}
static bool running(u64 tid,bool pm){u64 pid=0;return pm&&R_SUCCEEDED(pmdmntGetProcessId(&pid,tid))&&pid!=0;}
static char notice[128]="";
static bool pm_ready;
static bool conflict(void){return has_file(OLD_FLAG)||has_file(OLD_HOST_FLAG)||running(ORIGINAL_TID,pm_ready)||running(ORIGINAL_HELPER_TID,pm_ready);}
static bool installed(void){return has_file(HOST_NSP)&&has_file(HELPER_NSP);}
static Service ctl;
static bool active;
static void close_control(void){if(active)serviceClose(&ctl);active=false;}
static bool get_status(StreamStatus *s){
    if(!running(HOST_TID,pm_ready)){close_control();return false;}
    if(!active){
        /* Match the upstream manager's process guard: avoid deferred SM
           requests when the module is absent. Its service is registered at
           launch; a failed dispatch is retried on the next refresh. */
        active=R_SUCCEEDED(smGetService(&ctl,"3swds"));
    }
    if(!active)return false;
    if(R_FAILED(serviceDispatchOut(&ctl,0,*s))){close_control();return false;}
    return s->version>=4;
}
static void toggle_stream(bool enabled,bool status){
    mkdir("sdmc:/config",0777);mkdir(CFG,0777);
    bool saved=enabled? (unlink(OFF)==0||!has_file(OFF)):touch(OFF);
    if(!saved){snprintf(notice,sizeof notice,"Could not save stream setting.");return;}
    if(status&&active){
        u8 v=enabled?1:0;
        if(R_FAILED(serviceDispatchIn(&ctl,1,v))){
            close_control();snprintf(notice,sizeof notice,"Saved. Reboot to apply.");return;
        }
    }
    snprintf(notice,sizeof notice,!status?"Preference saved. Start the host to apply.":enabled?"Streaming enabled.":"Streaming disabled.");
}
static void toggle_boot(void){
    if(has_file(BOOT_FLAG)){
        if(unlink(BOOT_FLAG)!=0){snprintf(notice,sizeof notice,"Could not remove auto-start flag.");return;}
        snprintf(notice,sizeof notice,"Auto-start OFF. Reboot to stop host.");
    }else{
        if(has_file(CFG "/update-incomplete")){snprintf(notice,sizeof notice,"Incomplete update: keep auto-start OFF and recover backups.");return;}
        if(!installed()){snprintf(notice,sizeof notice,"Host files missing. Install the Switch ZIP.");return;}
        if(conflict()){
            snprintf(notice,sizeof notice,"Disable original Frame Tap first, then reboot.");return;
        }
        mkdir("sdmc:/atmosphere/contents/4200000000035D51/flags",0777);
        if(!touch(BOOT_FLAG)){snprintf(notice,sizeof notice,"Could not enable auto-start.");return;}
        snprintf(notice,sizeof notice,"Auto-start ON. Reboot to start host.");
    }
}
static void launcher_result(char *dst,size_t cap){
    snprintf(dst,cap,"Not recorded yet");
    FILE *f=fopen(CFG "/launcher.txt","r");if(!f)return;
    char line[256];while(fgets(line,sizeof line,f)){
        if(strncmp(line,"result=",7)==0){line[strcspn(line,"\r\n")]=0;snprintf(dst,cap,"%s",line+7);break;}
    }fclose(f);
}
static void draw_console(bool net,bool status,const StreamStatus *s){
    consoleClear();
    const char *cyan="\x1b[36m",*green="\x1b[32m",*yellow="\x1b[33m",*white="\x1b[37m",*reset="\x1b[0m";
    printf("%s\n  3 S W I T C H D S   /   H O S T%s\n",cyan,reset);
    printf("  v0.1.1-beta   |   New Nintendo 3DS Remote Play\n");
    printf("  Based on Frame Tap 0.7.26 - SrJxrx\n");
    printf("  --------------------------------------------------------\n\n");
    bool files=installed();
    bool blocked=conflict();
    bool enabled=status?s->enabled!=0:!has_file(OFF);
    u32 ip=0;
    char address[INET_ADDRSTRLEN]="No Wi-Fi / LAN";
    if(net&&R_SUCCEEDED(nifmGetCurrentIpAddress(&ip))&&ip!=0)inet_ntop(AF_INET,&ip,address,sizeof address);
    printf("  %sSWITCH ADDRESS%s   %s : 9950\n\n",cyan,reset,address);
    printf("  %-20s %s%s%s\n","Host components",files?green:yellow,files?"Installed":"Missing files",reset);
    printf("  %-20s %s%s%s\n","Background host",status?green:yellow,status?"Running":"Not ready",reset);
    printf("  %-20s %s%s%s\n","Remote play",enabled?green:yellow,enabled?"Enabled":"Disabled",reset);
    printf("  %-20s %s\n","Start at boot",has_file(BOOT_FLAG)?"ON":"OFF");
    printf("  %-20s %s\n","3DS viewer",status&&(s->reserved3&4)?"Connected":"Waiting");
    printf("  %-20s 512 x 288 / 30fps (target)\n","Video");
    if(status&&s->width&&s->height)printf("  %-20s %u x %u / %u.%u fps\n","Live",s->width,s->height,s->fps_x10/10,s->fps_x10%10);
    char launch[64];launcher_result(launch,sizeof launch);
    printf("  %-20s %s\n","Launcher result",launch);
    if(blocked)printf("\n  %sOriginal Frame Tap active or auto-start enabled.\n  Disable it and reboot before using this host.%s\n",yellow,reset);
    if(!files)printf("\n  %sCopy both folders from the host ZIP to SD root.%s\n",yellow,reset);
    printf("\n  %sA%s  Toggle remote play     %sY%s  Toggle auto-start\n",white,reset,white,reset);
    printf("  %sX%s  Refresh                %s+%s  Exit to HOME\n",white,reset,white,reset);
    printf("  L  Check / install update (disable auto-start, reboot first)\n");
    printf("\n  %s%s%s\n",cyan,notice,reset);
    printf("  Trusted private LAN only. Turn off when not playing.\n");
}
static void draw_graphic(Framebuffer *fb,bool net,bool status,const StreamStatus *s){
    UiState u={0};
    u.installed=installed();u.conflict=conflict();u.boot=has_file(BOOT_FLAG);
    u.ready=status;u.enabled=status?s->enabled!=0:!has_file(OFF);
    u.viewer=status&&(s->reserved3&4);u.pm_ok=pm_ready;
    u32 ip=0;
    u.network=net&&R_SUCCEEDED(nifmGetCurrentIpAddress(&ip))&&ip!=0&&inet_ntop(AF_INET,&ip,u.ip,sizeof u.ip)!=NULL;
    launcher_result(u.launcher,sizeof u.launcher);
    snprintf(u.notice,sizeof u.notice,"%s",notice);
    if(status&&s->width&&s->height)snprintf(u.live,sizeof u.live,"Live: %u x %u / %u.%u fps",s->width,s->height,s->fps_x10/10,s->fps_x10%10);
    u32 stride=0;uint32_t *pixels=framebufferBegin(fb,&stride);
    if(pixels&&stride>=UI_W*sizeof(*pixels))ui_draw(pixels,stride/sizeof(*pixels),&u);
    framebufferEnd(fb);
}
typedef struct { Framebuffer *fb; PadState *pad; bool graphical,net,status; StreamStatus *s; u64 last; } UpdateUi;
static bool update_progress(const char *msg,void *arg){
    UpdateUi *u=arg;padUpdate(u->pad);
    if(!appletMainLoop()||(padGetButtonsDown(u->pad)&HidNpadButton_B))return false;
    u64 now=armTicksToNs(armGetSystemTick());
    if(!u->last||now-u->last>=UINT64_C(250000000)){
        snprintf(notice,sizeof notice,"%s",msg);
        if(u->graphical)draw_graphic(u->fb,u->net,u->status,u->s);
        else {draw_console(u->net,u->status,u->s);consoleUpdate(NULL);}
        u->last=now;
    }
    return true;
}
int main(void){
    Framebuffer fb={0};
    bool graphical=R_SUCCEEDED(framebufferCreate(&fb,nwindowGetDefault(),UI_W,UI_H,PIXEL_FORMAT_RGBA_8888,2));
    if(graphical&&R_FAILED(framebufferMakeLinear(&fb))){framebufferClose(&fb);graphical=false;}
    if(!graphical)consoleInit(NULL);
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad;padInitializeDefault(&pad);
    hidInitializeTouchScreen();
    pm_ready=R_SUCCEEDED(pmdmntInitialize());
    const bool net=R_SUCCEEDED(nifmInitialize(NifmServiceType_User));
    StreamStatus s={0};bool status=get_status(&s);
    unsigned frame=0, notice_ticks=0;
    bool touched=false, updated=false;
    HostUpdate pending={0};
    while(appletMainLoop()){
        padUpdate(&pad);u64 keys=padGetButtonsDown(&pad);
        UiAction action=UI_NONE;
        if(graphical){
            HidTouchScreenState ts={0};
            bool down=hidGetTouchScreenStates(&ts,1)>0&&ts.count>0;
            if(down&&!touched)action=ui_hit(ts.touches[0].x,ts.touches[0].y);
            touched=down;
        }
        if((keys&(HidNpadButton_Plus|HidNpadButton_B))||action==UI_EXIT)break;
        if(!updated&&((keys&HidNpadButton_A)||action==UI_STREAM)){toggle_stream(!(status?s.enabled:!has_file(OFF)),status);notice_ticks=240;}
        if(!updated&&((keys&HidNpadButton_Y)||action==UI_BOOT)){toggle_boot();notice_ticks=240;}
        if(!updated&&((keys&HidNpadButton_L)||action==UI_UPDATE)){
            UpdateUi u={&fb,&pad,graphical,net,status,&s,0};
            char err[128]={0};
            if(!pending.size){
                const int result=update_check(&pending,err,sizeof err,update_progress,&u);
                if(result>0)snprintf(notice,sizeof notice,"%s ready. Press L again to install.",pending.tag);
                else snprintf(notice,sizeof notice,"%s",result==0?"Already on the latest host release.":err);
            }else if(!pm_ready||has_file(BOOT_FLAG)||running(HOST_TID,pm_ready)||running(HELPER_TID,pm_ready)){
                snprintf(notice,sizeof notice,"Turn auto-start OFF, reboot, and open this manager to update.");
            }else if(update_install(&pending,err,sizeof err,update_progress,&u)){
                updated=true;snprintf(notice,sizeof notice,"Update installed. Exit and reopen to enable auto-start.");
            }else snprintf(notice,sizeof notice,"%s",err);
            notice_ticks=updated?0:600;
        }
        bool expired=notice_ticks&&--notice_ticks==0;
        if(expired)notice[0]=0;
        if(keys||action!=UI_NONE||expired||(frame%30)==0){
            status=get_status(&s);
            if(graphical)draw_graphic(&fb,net,status,&s);else draw_console(net,status,&s);
        }
        ++frame;
        if(!graphical)consoleUpdate(NULL);
        svcSleepThread(16666667);
    }
    close_control();if(net)nifmExit();if(pm_ready)pmdmntExit();
    if(graphical)framebufferClose(&fb);else consoleExit(NULL);
    return 0;
}
