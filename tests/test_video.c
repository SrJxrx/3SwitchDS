#define _POSIX_C_SOURCE 200809L
#include "h264.h"
#include "link.h"
#include "dvr.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
static unsigned char *fixture;static size_t length;
static void check_fixture(const char *path,unsigned w,unsigned h,unsigned profile){
    FILE *f=fopen(path,"rb");assert(f);
    assert(!fseek(f,0,SEEK_END));long len=ftell(f);assert(len>0&&len<DL_DVR_CAP);rewind(f);
    fixture=malloc((size_t)len);assert(fixture);
    length=fread(fixture,1,(size_t)len,f);fclose(f);assert(length==(size_t)len);
    size_t cursor=0;dl_nal nal;unsigned nsps=0,nidr=0;
    while(dl_next_nal(fixture,length,&cursor,&nal)){
        if(nal.type==7){dl_sps s;assert(dl_parse_sps(nal.data,nal.size,&s));assert(s.width==w&&s.height==h&&s.profile==profile&&s.chroma==1&&s.bit_depth==8&&s.progressive);nsps++;printf("SPS: %ux%u profile %u level %u refs %u\n",s.width,s.height,s.profile,s.level,s.refs);}
        if(nal.type==5)nidr++;
    }
    assert(nsps>0&&nidr>0);
}
typedef struct {int fd;char version;} peer;
static void *mock(void *arg){
    peer *p=arg;uint8_t hello[10]="SysDVR|03",req[16],res[72]={6},h[18]={0xcc,0xcc,0xcc,0xcc};
    hello[8]=p->version;
    assert(!dl_io(p->fd,hello,sizeof hello,true,1000));
    assert(!dl_io(p->fd,req,sizeof req,false,1000));
    const unsigned char want[16]={0xaa,0xaa,0xaa,0xaa,'0',(unsigned char)p->version,1,2};
    assert(!memcmp(req,want,sizeof want));
    assert(!dl_io(p->fd,res,p->version=='3'?72:4,true,1000));
    h[4]=(uint8_t)length;h[5]=(uint8_t)(length>>8);h[6]=(uint8_t)(length>>16);h[8]=0x78;h[9]=0x56;h[10]=0x34;h[11]=0x12;h[16]=0x15;h[17]=0xff;
    // Split header, then payload; validates reads over a stream.
    assert(!dl_io(p->fd,h,7,true,1000));assert(!dl_io(p->fd,h+7,11,true,1000));
    assert(!dl_io(p->fd,fixture,length,true,1000));
    close(p->fd);return NULL;
}
static void check_protocol(char v){
    int fd[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));peer p={fd[0],v};
    pthread_t th;assert(!pthread_create(&th,NULL,mock,&p));
    assert(dl_dvr_negotiate(fd[1])==v-'0');
    uint8_t *buf=malloc(length);assert(buf);
    dl_dvr_header h;assert(!dl_dvr_read(fd[1],&h,buf,length));
    assert(h.length==length&&h.usec==0x12345678&&h.kind==0x15&&!memcmp(buf,fixture,length));
    assert(dl_dvr_read(fd[1],&h,buf,length)<0);
    close(fd[1]);assert(!pthread_join(th,NULL));free(buf);
    printf("SysDVR protocol 0%c: fragmented TCP-style stream handshake and payload OK\n",v);
}
int main(void){
    signal(SIGPIPE,SIG_IGN);
    check_fixture("fixtures/mvd_400.h264",400,224,66);
    check_protocol('2');check_protocol('3');free(fixture);
    check_fixture("fixtures/probe_720.h264",1280,720,100);free(fixture);
    dl_dvr_header h;uint8_t header[18]={0xcc,0xcc,0xcc,0xcc,1,0,0,0,0,0,0,0,0,0,0,0,5,255};
    assert(dl_dvr_parse_header(header,&h));header[16]=9;assert(!dl_dvr_parse_header(header,&h));
    header[16]=5;header[7]=1;assert(!dl_dvr_parse_header(header,&h));header[7]=0;header[0]=0;assert(!dl_dvr_parse_header(header,&h));
    unsigned char invalid[]={0x67,0,0,0,0};dl_sps s;assert(!dl_parse_sps(invalid,sizeof invalid,&s));
    // Deterministic random malformed payloads and prefix inspection under sanitizers.
    uint32_t rng=123;for(unsigned k=0;k<10000;k++){
        unsigned char r[128];for(unsigned j=0;j<sizeof r;j++){rng=rng*1664525u+1013904223u;r[j]=rng>>24;}r[0]=0x67;
        (void)dl_parse_sps(r,k%sizeof r,&s);
        size_t cursor=0;dl_nal n;while(dl_next_nal(r,sizeof r,&cursor,&n)){assert(n.size&&cursor<=sizeof r);}
    }
    puts("PASS: Annex B, SPS dimensions, SysDVR versions, invalid headers and malformed NALs");return 0;
}
