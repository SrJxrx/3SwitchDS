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
#include <stdatomic.h>
#ifdef __3DS__
#include <3ds.h>
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
/* Keep the original errno through close(), and report which operation failed. */
static _Atomic(const char *) last_stage = "idle";
const char *dl_net_stage(void) { return last_stage; }
static int fail_socket(int fd, const char *stage, int err) {
    last_stage = stage;
    if (fd >= 0) close(fd);
    errno = err;
    return -1;
}
static int nonblock(int fd) {
    int f = fcntl(fd, F_GETFL, 0);
    return f < 0 ? -1 : fcntl(fd, F_SETFL, f | O_NONBLOCK);
}
static int64_t now_ms(void) {
#ifdef __3DS__
    return (int64_t)osGetTime();
#else
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) return -1;
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
#endif
}
/* Some 3DS SOC implementations wait out long polls. Poll in short slices. */
static int waitfd(int fd, short events, int ms) {
    int64_t begin = now_ms();
    if (begin < 0) return -1;
    for (;;) {
        int64_t elapsed = now_ms() - begin;
        if (elapsed < 0 || elapsed >= ms) { errno = ETIMEDOUT; return -1; }
        int left = ms - (int)elapsed;
        struct pollfd p = {.fd = fd, .events = events};
        int r = poll(&p, 1, left > 100 ? 100 : left);
        if (r < 0) { if (errno == EINTR) continue; return -1; }
        if (!r) continue;
        if (p.revents & POLLNVAL) { errno = EBADF; return -1; }
        if (p.revents & events) return 0;
        if (p.revents & (POLLERR | POLLHUP)) { errno = ECONNRESET; return -1; }
    }
}
int dl_io(int fd, void *data, size_t n, bool writing, int timeout_ms) {
    uint8_t *p = data;
    int64_t start = now_ms();
    last_stage = writing ? "send" : "receive";
    if (start < 0) return -1;
    while (n) {
        int64_t elapsed = now_ms() - start;
        if (elapsed < 0 || elapsed >= timeout_ms) { errno = ETIMEDOUT; return -1; }
        if (waitfd(fd, writing ? POLLOUT : POLLIN, timeout_ms - (int)elapsed) < 0) return -1;
        size_t part = n > 4096 ? 4096 : n;
        ssize_t got = writing ? send(fd, p, part, MSG_NOSIGNAL) : recv(fd, p, part, 0);
        if (got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) continue;
        if (got == 0) { errno = ECONNRESET; return -1; }
        if (got < 0) return -1;
        p += got; n -= (size_t)got;
    }
    return 0;
}
static int tune(int fd) {
    int one = 1;
    (void)setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    if (nonblock(fd) < 0) return fail_socket(fd, "nonblocking", errno);
    return fd;
}
int dl_listen_port(uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { last_stage = "socket"; return -1; }
    int one = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&a, sizeof a) < 0) return fail_socket(fd, "bind", errno);
    if (listen(fd, 4) < 0) return fail_socket(fd, "listen", errno);
    if (nonblock(fd) < 0) return fail_socket(fd, "nonblocking", errno);
    return fd;
}
int dl_listen(void) { return dl_listen_port(DL_PORT); }
int dl_accept_peer(int fd, char *ipv4, size_t capacity) {
    struct sockaddr_in peer = {0};
    socklen_t len = sizeof peer;
    last_stage = "accept";
    int client = accept(fd, (struct sockaddr *)&peer, &len);
    if (client < 0) return -1;
    if (ipv4 && capacity) {
        ipv4[0] = '\0';
        (void)inet_ntop(AF_INET, &peer.sin_addr, ipv4, capacity);
    }
    return tune(client);
}
int dl_accept(int fd) { return dl_accept_peer(fd, NULL, 0); }
int dl_connect_port(const char *ip, uint16_t port) {
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_port = htons(port);
    last_stage = "parse IPv4";
    if (inet_pton(AF_INET, ip, &a.sin_addr) != 1) { errno = EINVAL; return -1; }
    last_stage = "socket";
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    fd = tune(fd);
    if (fd < 0) return -1;
    last_stage = "connect";
    int ret = connect(fd, (struct sockaddr *)&a, sizeof a);
    if (ret != 0) {
        int e = errno;
        if (e != EINPROGRESS && e != EWOULDBLOCK && e != EAGAIN && e != EALREADY)
            return fail_socket(fd, "connect", e);
        if (waitfd(fd, POLLOUT, 8000) < 0)
            return fail_socket(fd, "wait TCP", errno);
#ifdef __3DS__
        /* libctru issue #412: SO_ERROR can be stale (e.g. -26) on a
         * connected socket. Peek at the receive side instead. No bytes
         * are consumed, and our first protocol reply verifies the peer. */
        char byte;
        ssize_t n;
        do { n = recv(fd, &byte, 1, MSG_PEEK); } while (n < 0 && errno == EINTR);
        if (n == 0) return fail_socket(fd, "TCP peer closed", ECONNRESET);
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
            return fail_socket(fd, "TCP confirm", errno);
#else
        e = 0;
        socklen_t n = sizeof e;
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &n) < 0)
            return fail_socket(fd, "SO_ERROR", errno);
        if (e) return fail_socket(fd, "TCP confirm", e);
#endif
    }
    last_stage = "TCP ready";
    return fd;
}
int dl_connect(const char *ip) { return dl_connect_port(ip, DL_PORT); }
static int io(int fd,void *data,size_t n,bool writing){return dl_io(fd,data,n,writing,3500);}
int dl_exchange(int fd,uint32_t seq,uint32_t buttons,uint8_t frame[DL_BYTES]){uint8_t h[DL_REPLY];dl_request(h,seq,buttons);if(io(fd,h,DL_REQ,true)||io(fd,h,DL_REPLY,false))return -1;if(!dl_check_reply(h,seq)){last_stage="protocol reply";errno=EPROTO;return -1;}return io(fd,frame,DL_BYTES,false);}
int dl_serve_one(int fd,dl_scene *s,uint8_t frame[DL_BYTES]){uint8_t h[DL_REPLY];uint32_t seq,b;if(io(fd,h,DL_REQ,false)||!dl_read_request(h,&seq,&b))return -1;dl_step(s,b);dl_render(s,frame);dl_reply(h,seq);return io(fd,h,DL_REPLY,true)||io(fd,frame,DL_BYTES,true)?-1:0;}

