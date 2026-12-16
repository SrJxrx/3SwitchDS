#define _POSIX_C_SOURCE 200809L
#include "link.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
static int listener;
static void *server(void *unused){(void)unused;int fd=-1;char peer[16]={0};for(int n=0;n<10000&&fd<0;n++) {fd=dl_accept_peer(listener,peer,sizeof peer);if(fd<0){struct timespec t={0,1000000};nanosleep(&t,0);}}assert(fd>=0);assert(!strcmp(peer,"127.0.0.1"));dl_scene s={80,45,0};uint8_t frame[DL_BYTES];for(unsigned i=0;i<12;i++)assert(dl_serve_one(fd,&s,frame)==0);assert(dl_serve_one(fd,&s,frame)==-1);close(fd);return NULL;}
int main(void){signal(SIGPIPE,SIG_IGN);uint8_t h[12];uint32_t a,b;dl_request(h,0x98765432,DL_A|DL_LEFT);assert(dl_read_request(h,&a,&b)&&a==0x98765432&&b==(DL_A|DL_LEFT));h[0]='X';assert(!dl_read_request(h,&a,&b));dl_request(h,2,0);h[8]=0x80;assert(!dl_read_request(h,&a,&b));dl_reply(h,4);assert(dl_check_reply(h,4)&&!dl_check_reply(h,5));h[8]^=1;assert(!dl_check_reply(h,4));dl_scene s={80,45,0};uint8_t want[DL_BYTES],got[DL_BYTES];listener=dl_listen();assert(listener>=0);pthread_t th;assert(pthread_create(&th,NULL,server,NULL)==0);int fd=dl_connect("127.0.0.1");assert(fd>=0);for(unsigned i=0;i<12;i++){uint32_t k=i<5?DL_UP|DL_A:DL_RIGHT|DL_B;dl_step(&s,k);dl_render(&s,want);assert(dl_exchange(fd,i+1,k,got)==0);assert(!memcmp(want,got,sizeof want));}close(fd);assert(!pthread_join(th,NULL));close(listener);assert(dl_connect("invalid")<0);for(int i=0;i<200;i++)dl_step(&s,DL_LEFT|DL_UP);assert(s.x==7&&s.y==7);puts("PASS: protocol, 12 real TCP loopback frames (345600 bytes), remote controls, disconnect, invalid headers, bounds");return 0;}
