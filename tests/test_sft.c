#include "sft.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include <pthread.h>
static void le32(uint8_t *p,uint32_t v){for(int i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));}
static void header(uint8_t h[32],unsigned flags,unsigned w,unsigned height,unsigned len){
    memset(h,0,32);memcpy(h,"SFTR",4);h[4]=2;h[6]=(uint8_t)flags;h[7]=(uint8_t)(flags>>8);
    le32(h+8,w);le32(h+12,height);le32(h+20,len);le32(h+28,25);
}
static void *server(void *arg){
    int fd=*(int*)arg;
    uint8_t h[32];header(h,DL_SFT_VIDEO|DL_SFT_KEY|DL_SFT_INPUT,1280,720,5);
    for(int i=0;i<32;i++)assert(write(fd,h+i,1)==1);
    uint8_t payload[5]={0,0,1,0x65,0x88};assert(write(fd,payload,5)==5);
    close(fd);return NULL;
}
int main(void){
    uint8_t h[32];dl_sft_packet p;
    header(h,DL_SFT_VIDEO|DL_SFT_KEY|DL_SFT_INPUT,1280,720,1200);
    assert(dl_sft_parse(h,&p)&&p.width==1280&&p.height==720&&p.length==1200&&p.sequence==25);
    h[0]='X';assert(!dl_sft_parse(h,&p));
    header(h,DL_SFT_VIDEO,1280,720,DL_SFT_CAP+1);assert(!dl_sft_parse(h,&p));
    header(h,DL_SFT_VIDEO,1281,720,32);assert(!dl_sft_parse(h,&p));
    header(h,DL_SFT_AUDIO,48000,2,4096);assert(dl_sft_parse(h,&p));
    header(h,DL_SFT_AUDIO|DL_SFT_STATUS|DL_SFT_INPUT,0,0,192);assert(dl_sft_parse(h,&p));
    header(h,DL_SFT_AUDIO|DL_SFT_REPORT,0,1,1024);assert(dl_sft_parse(h,&p));
    header(h,0,0,0,0);assert(dl_sft_parse(h,&p));
    header(h,DL_SFT_AUDIO|DL_SFT_VIDEO,400,224,100);assert(!dl_sft_parse(h,&p));
    uint8_t msg[32];dl_sft_pad(msg,true,(1ull<<18)|1,-32767,32767,99999,-99999);
    assert(!memcmp(msg,"SFTI\1\0\0\0",8)&&msg[8]==1&&msg[10]==4);
    assert(msg[16]==1&&msg[17]==0x80&&msg[18]==0xff&&msg[19]==0xff);
    assert(msg[20]==0xff&&msg[21]==0x7f&&msg[24]==0xff&&msg[25]==0x7f);
    assert(msg[28]==1&&msg[29]==0x80);
    dl_sft_pad(msg,false,~0ull,9,8,7,6);
    for(int i=4;i<32;i++)assert(msg[i]==0);
    int fd[2];assert(socketpair(AF_UNIX,SOCK_STREAM,0,fd)==0);
    pthread_t t;assert(!pthread_create(&t,NULL,server,&fd[1]));
    uint8_t data[5];assert(dl_sft_read(fd[0],&p,data,5)==0);
    assert(p.length==5&&data[3]==0x65&&data[4]==0x88);
    close(fd[0]);assert(!pthread_join(t,NULL));
    puts("PASS: SFTR v2 headers, audio/status/limits, fragmented packet, SFTI controls and neutral disconnect");
    return 0;
}
