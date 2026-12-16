#include <switch.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "link.h"
#include "diaglog.h"

#define LOG "sdmc:/switch/duallink-host.log"
#define HTTP_PORT 8080
static uint8_t frame[DL_BYTES];
static bool nifm_ready, request_created, request_submitted;
static NifmRequest request;
static int request_state = -1;
static unsigned accepted_total;
static char address[INET_ADDRSTRLEN] = "unavailable";

static u64 ms(void) {
    return armTicksToNs(armGetSystemTick()) / 1000000;
}
static bool again(int e) { return e == EWOULDBLOCK || e == EAGAIN || e == EINTR; }

static void report_ip(void) {
    if (!nifm_ready) {
        struct in_addr ip = {.s_addr = (in_addr_t)gethostid()};
        if (!inet_ntop(AF_INET, &ip, address, sizeof address))
            snprintf(address, sizeof address, "unavailable");
        printf("IPv4 (fallback): %s\n", address);
        return;
    }
    u32 ip=0, mask=0, gateway=0, dns1=0, dns2=0, strength=0;
    NifmInternetConnectionType type=0;
    NifmInternetConnectionStatus state=0;
    Result rc = nifmGetCurrentIpConfigInfo(&ip,&mask,&gateway,&dns1,&dns2);
    if (R_SUCCEEDED(rc)) {
        struct in_addr a={.s_addr=ip}, m={.s_addr=mask}, g={.s_addr=gateway};
        char subnet[INET_ADDRSTRLEN]="?", router[INET_ADDRSTRLEN]="?";
        inet_ntop(AF_INET,&a,address,sizeof address);
        inet_ntop(AF_INET,&m,subnet,sizeof subnet);
        inet_ntop(AF_INET,&g,router,sizeof router);
        printf("IPv4: %s  Mask: %s\nGateway: %s\n",address,subnet,router);
        diag_log(LOG,"IPv4=%s mask=%s gateway=%s",address,subnet,router);
    } else {
        printf("NIFM IP result: %08x\n",(unsigned)rc);
        diag_log(LOG,"nifmGetCurrentIpConfigInfo=%08x",(unsigned)rc);
        struct in_addr fallback={.s_addr=(in_addr_t)gethostid()};
        inet_ntop(AF_INET,&fallback,address,sizeof address);
        printf("IPv4 fallback: %s\n",address);
    }
    rc=nifmGetInternetConnectionStatus(&type,&strength,&state);
    printf("NIFM status %08x type=%d state=%d bars=%u\n",
           (unsigned)rc,(int)type,(int)state,(unsigned)strength);
    diag_log(LOG,"NIFM status=%08x type=%d state=%d bars=%u",
             (unsigned)rc,(int)type,(int)state,(unsigned)strength);
}

static int open_listener(unsigned port) {
    int fd=dl_listen_port((uint16_t)port);
    int e=errno;
    Result br=socketGetLastResult();
    if(fd<0){
        printf("TCP %u: %s error %d (%08x)\n",port,dl_net_stage(),e,(unsigned)br);
        if(e==ENOBUFS) printf("ENOBUFS: socket buffers exhausted.\n");
        diag_log(LOG,"listen %u stage=%s errno=%d bsd=%08x",port,dl_net_stage(),e,(unsigned)br);
        return -1;
    }
    struct sockaddr_in local={0}; socklen_t len=sizeof local;
    char bound[INET_ADDRSTRLEN]="?";
    int rc=getsockname(fd,(struct sockaddr*)&local,&len);
    int ge=errno;
    if(rc==0) inet_ntop(AF_INET,&local.sin_addr,bound,sizeof bound);
    int flags=fcntl(fd,F_GETFL,0);
    printf("TCP %u: fd=%d bound=%s:%u\n",port,fd,bound,(unsigned)ntohs(local.sin_port));
    printf("  getsockname=%d flags=%x nonblock=%s\n",rc,flags,flags>=0&&(flags&O_NONBLOCK)?"yes":"NO");
    diag_log(LOG,"listen port=%u fd=%d getsockname=%d errno=%d bound=%s:%u flags=%x",port,fd,rc,ge,bound,(unsigned)ntohs(local.sin_port),flags);
    if(flags<0 || !(flags&O_NONBLOCK)){
        printf("Cannot safely accept on %u. Closed.\n",port);
        close(fd); return -1;
    }
    return fd;
}

typedef struct { int fd; unsigned port; int last_error; u64 last_log; } Listener;
typedef struct { int fd; unsigned port; u64 started; bool demo, http_mode; size_t request_used; char request_buf[2048]; } Client;

static void try_accept(Listener *l, Client *c) {
    if(l->fd<0 || c->fd>=0) return;
    char peer[INET_ADDRSTRLEN]="?";
    int fd=dl_accept_peer(l->fd,peer,sizeof peer);
    int e=errno;
    Result br=socketGetLastResult();
    u64 now=ms();
    if(fd<0){
        if(!again(e) && (e!=l->last_error || now-l->last_log>=5000)){
            printf("Accept %u: errno=%d BSD=%08x (%s)\n",l->port,e,(unsigned)br,dl_net_stage());
            if(e==ENOBUFS)printf("ENOBUFS: exit and retry with B.\n");
            diag_log(LOG,"accept %u errno=%d BSD=%08x stage=%s",l->port,e,(unsigned)br,dl_net_stage());
            l->last_error=e; l->last_log=now;
        }
        return;
    }
    ++accepted_total;
    printf("TCP accepted %s -> %u (#%u)\n",peer,l->port,accepted_total);
    diag_log(LOG,"accepted peer=%s port=%u count=%u",peer,l->port,accepted_total);
    *c=(Client){.fd=fd,.port=l->port,.started=now};
}

static void disconnect(Client *c, const char *why) {
    printf("TCP %u: %s\n",c->port,why);
    diag_log(LOG,"TCP %u: %s",c->port,why);
    close(c->fd); c->fd=-1;
}

static void send_http(Client *c) {
    /* A bounded, read-only local diagnostic. No file or control endpoints. */
    if(c->request_used>=sizeof c->request_buf-1){disconnect(c,"HTTP request too large");return;}
    ssize_t n=recv(c->fd,c->request_buf+c->request_used,sizeof c->request_buf-1-c->request_used,0);
    if(n<0 && again(errno)){
        if(ms()-c->started>8000)disconnect(c,"HTTP idle timeout");
        return;
    }
    if(n<=0){disconnect(c,"HTTP read failed");return;}
    c->request_used+=(size_t)n;
    c->request_buf[c->request_used]='\0';
    const char *req=c->request_buf;
    if(!strstr(req,"\r\n\r\n"))return;
    if(strncmp(req,"GET ",4) && strncmp(req,"HEAD ",5)){
        disconnect(c,"not an HTTP GET/HEAD");return;
    }
    static const char body[]="DualLink Host 0.2.4 OK\nLocal TCP connection received by your Nintendo Switch.\n";
    char response[512];
    int bytes=snprintf(response,sizeof response,
        "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: %zu\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n%s",
        sizeof body-1, strncmp(req,"HEAD ",5)==0?"":body);
    if(bytes<0||(size_t)bytes>=sizeof response){disconnect(c,"HTTP format failed");return;}
    if(dl_io(c->fd,response,(size_t)bytes,true,1800)<0){
        int e=errno;
        printf("HTTP send errno=%d\n",e);
        diag_log(LOG,"HTTP send errno=%d",e);
        disconnect(c,"HTTP send failed");
        return;
    }
    shutdown(c->fd,SHUT_WR);
    disconnect(c,"HTTP 200 OK sent");
}

static void service_client(Client *c, dl_scene *scene, unsigned *frames) {
    if(c->fd<0) return;
    if(c->http_mode){send_http(c);return;}
    char first;
    ssize_t n=recv(c->fd,&first,1,MSG_PEEK);
    int e=errno;
    if(n<0 && again(e)){
        if(ms()-c->started>8000) disconnect(c,"idle timeout");
        return;
    }
    if(n<=0){
        if(n<0) { printf("recv/peek errno=%d BSD=%08x\n",e,(unsigned)socketGetLastResult()); diag_log(LOG,"peek errno=%d",e); }
        disconnect(c,"peer closed or recv error"); return;
    }
    if(!c->demo) {
        if(first=='G'||first=='H'){c->http_mode=true;send_http(c);return;}
        if(c->port!=DL_PORT || first!='D'){disconnect(c,"unknown protocol (use http://)");return;}
        c->demo=true;
        *scene=(dl_scene){DL_W/2,DL_H/2,0}; *frames=0;
        printf("DualLink demo connected.\n"); diag_log(LOG,"demo protocol started");
    }
    if(dl_serve_one(c->fd,scene,frame)<0){
        int err=errno;
        printf("Demo failure: %s errno=%d\n",dl_net_stage(),err);
        diag_log(LOG,"demo failed stage=%s errno=%d",dl_net_stage(),err);
        disconnect(c,"demo disconnected");
    } else {
        ++*frames; c->started=ms();
        printf("\rFrames %u X=%d Y=%d Color=%u   ",*frames,scene->x,scene->y,scene->color);
    }
}

int main(void) {
    diag_begin(LOG);
    diag_log(LOG,"host 0.2.4 main entered");
    consoleInit(NULL);
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad; padInitializeDefault(&pad);
    printf("DualLink Host 0.2.4 - LAN diagnostic\n");
    printf("Boot OK. A: 4 buffers  B: 8 buffers  +: exit\n");
    consoleUpdate(NULL);

    bool sockets_ready=false, attempted=false;
    Listener demo={.fd=-1,.port=DL_PORT}, http={.fd=-1,.port=HTTP_PORT};
    Client demo_client={.fd=-1}, http_client={.fd=-1};
    dl_scene scene={DL_W/2,DL_H/2,0}; unsigned frames=0;
    u64 heartbeat=0, request_started=0;
    while(appletMainLoop()){
        padUpdate(&pad);
        u64 down=padGetButtonsDown(&pad);
        if(down&HidNpadButton_Plus)break;
        if(!attempted&&(down&(HidNpadButton_A|HidNpadButton_B))){
            attempted=true;
            SocketInitConfig cfg=*socketGetDefaultInitConfig();
            /* Preserve the small fixed TCP buffers and single IPC session.
             * An efficiency of 1 exhausted the pool after the first socket
             * on real hardware. Use the standard factor 4, or 8 if selected. */
            cfg.num_bsd_sessions=1;
            cfg.sb_efficiency=(down&HidNpadButton_B)?8:4;
            cfg.tcp_tx_buf_max_size=0; cfg.tcp_rx_buf_max_size=0;
            printf("Initializing BSD: buffer factor=%u\n",(unsigned)cfg.sb_efficiency);
            consoleUpdate(NULL);
            diag_log(LOG,"BSD config efficiency=%u sessions=%u",(unsigned)cfg.sb_efficiency,(unsigned)cfg.num_bsd_sessions);
            Result rc=socketInitialize(&cfg); diag_log(LOG,"socketInitialize=%08x",(unsigned)rc);
            printf("BSD result: %08x\n",(unsigned)rc);
            if(R_SUCCEEDED(rc)){
                sockets_ready=true;
                rc=nifmInitialize(NifmServiceType_User);
                nifm_ready=R_SUCCEEDED(rc);
                printf("NIFM init: %08x\n",(unsigned)rc); diag_log(LOG,"nifm init=%08x",(unsigned)rc);
                report_ip();
                demo.fd=open_listener(DL_PORT);
                http.fd=open_listener(HTTP_PORT);
                if(http.fd>=0) printf("Phone: http://%s:%d/\n",address,HTTP_PORT);
                else if(demo.fd>=0) printf("Phone: http://%s:%d/\n",address,DL_PORT);
                else printf("No listeners. Exit and retry with B.\n");
                if(demo.fd>=0) printf("3DS: %s:%d\n",address,DL_PORT);
                printf("Y: refresh IP; X: optional NIFM request\n");
                heartbeat=ms();
            }
        }
        if(sockets_ready){
            if(down&HidNpadButton_Y)report_ip();
            if(nifm_ready&&(down&HidNpadButton_X)&&!request_submitted){
                Result rc=nifmCreateRequest(&request,true);
                request_created=R_SUCCEEDED(rc);
                printf("NIFM create: %08x\n",(unsigned)rc); diag_log(LOG,"NIFM create=%08x",(unsigned)rc);
                if(request_created){
                    rc=nifmRequestSubmit(&request);
                    printf("NIFM submit: %08x\n",(unsigned)rc); diag_log(LOG,"NIFM submit=%08x",(unsigned)rc);
                    request_submitted=R_SUCCEEDED(rc); request_started=ms();
                    if(!request_submitted){nifmRequestClose(&request);request_created=false;}
                }
            }
            if(request_submitted){
                NifmRequestState state=0;
                Result rc=nifmGetRequestState(&request,&state);
                if(R_SUCCEEDED(rc)&&request_state!=(int)state){
                    request_state=(int)state;
                    printf("NIFM request state=%d\n",request_state); diag_log(LOG,"NIFM request state=%d",request_state);
                }
                if(request_state==(int)NifmRequestState_Available){ /* Keep request alive until exit. */ }
                else if(ms()-request_started>15000){
                    printf("NIFM request unavailable. Continuing LAN.\n");
                    nifmRequestClose(&request); request_created=false; request_submitted=false; request_state=-1;
                }
            }
            try_accept(&demo,&demo_client);
            try_accept(&http,&http_client);
            service_client(&http_client,&scene,&frames);
            service_client(&demo_client,&scene,&frames);
            if(ms()-heartbeat>=5000 && demo_client.fd<0 && http_client.fd<0){
                heartbeat=ms();
                printf("\rWaiting... TCP accepted: %u   ",accepted_total);
            }
        }
        consoleUpdate(NULL);
    }
    if(demo_client.fd>=0)close(demo_client.fd);
    if(http_client.fd>=0)close(http_client.fd);
    if(demo.fd>=0)close(demo.fd);
    if(http.fd>=0)close(http.fd);
    if(request_created)nifmRequestClose(&request);
    if(nifm_ready)nifmExit();
    if(sockets_ready)socketExit();
    consoleExit(NULL);
    return 0;
}
