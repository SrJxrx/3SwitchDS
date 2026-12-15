#define _POSIX_C_SOURCE 200809L
#include "link.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <poll.h>
#include <unistd.h>
#include <time.h>
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
static int nonblock(int fd){int f=fcntl(fd,F_GETFL,0);return f<0?-1:fcntl(fd,F_SETFL,f|O_NONBLOCK);}
static int waitfd(int fd,short events,int ms){struct pollfd p={.fd=fd,.events=events};int r=poll(&p,1,ms);return r>0&&(p.revents&events)?0:-1;}
static int64_t now_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t)!=0)return -1;return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
int dl_io(int fd,void *data,size_t n,bool writing,int timeout_ms){uint8_t *p=data;int64_t start=now_ms();if(start<0)return -1;while(n){int64_t now=now_ms();if(now<0||now-start>=timeout_ms)return -1;int remaining=(int)(timeout_ms-(now-start));if(waitfd(fd,writing?POLLOUT:POLLIN,remaining)<0)return -1;size_t part=n>4096?4096:n;ssize_t got=writing?send(fd,p,part,MSG_NOSIGNAL):recv(fd,p,part,0);if(got<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))continue;if(got<=0)return -1;p+=got;n-=(size_t)got;}return 0;}
static int tune(int fd){int one=1;(void)setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);if(nonblock(fd)<0){close(fd);return -1;}return fd;}
int dl_listen(void){int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)return -1;int one=1;(void)setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_port=htons(DL_PORT);a.sin_addr.s_addr=htonl(INADDR_ANY);if(bind(fd,(struct sockaddr*)&a,sizeof a)<0||listen(fd,1)<0||nonblock(fd)<0){close(fd);return -1;}return fd;}
int dl_accept(int fd){int client=accept(fd,NULL,NULL);return client<0?-1:tune(client);}
int dl_connect_port(const char *ip,uint16_t port){struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_port=htons(port);if(inet_pton(AF_INET,ip,&a.sin_addr)!=1)return -1;int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)return -1;fd=tune(fd);if(fd<0)return -1;if(connect(fd,(struct sockaddr*)&a,sizeof a)<0){if(errno!=EINPROGRESS&&errno!=EWOULDBLOCK){close(fd);return -1;}if(waitfd(fd,POLLOUT,2500)<0){close(fd);return -1;}int e=0;socklen_t n=sizeof e;if(getsockopt(fd,SOL_SOCKET,SO_ERROR,&e,&n)<0||e){close(fd);return -1;}}return fd;}
int dl_connect(const char *ip){return dl_connect_port(ip,DL_PORT);}
static int io(int fd,void *data,size_t n,bool writing){return dl_io(fd,data,n,writing,1200);}
int dl_exchange(int fd,uint32_t seq,uint32_t buttons,uint8_t frame[DL_BYTES]){uint8_t h[DL_REPLY];dl_request(h,seq,buttons);return io(fd,h,DL_REQ,true)||io(fd,h,DL_REPLY,false)||!dl_check_reply(h,seq)||io(fd,frame,DL_BYTES,false)?-1:0;}
int dl_serve_one(int fd,dl_scene *s,uint8_t frame[DL_BYTES]){uint8_t h[DL_REPLY];uint32_t seq,b;if(io(fd,h,DL_REQ,false)||!dl_read_request(h,&seq,&b))return -1;dl_step(s,b);dl_render(s,frame);dl_reply(h,seq);return io(fd,h,DL_REPLY,true)||io(fd,frame,DL_BYTES,true)?-1:0;}
