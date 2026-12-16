#ifndef DUAL_LINK_H
#define DUAL_LINK_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#define DL_PORT 37842
#define DL_W 160
#define DL_H 90
#define DL_BYTES (DL_W*DL_H*2)
#define DL_REQ 12
#define DL_REPLY 12
#define DL_UP 1u
#define DL_DOWN 2u
#define DL_LEFT 4u
#define DL_RIGHT 8u
#define DL_A 16u
#define DL_B 32u
#define DL_MASK 63u
typedef struct { int x,y; unsigned color; } dl_scene;
void dl_request(uint8_t out[DL_REQ], uint32_t seq, uint32_t buttons);
bool dl_read_request(const uint8_t in[DL_REQ], uint32_t *seq, uint32_t *buttons);
void dl_reply(uint8_t out[DL_REPLY], uint32_t seq);
bool dl_check_reply(const uint8_t in[DL_REPLY], uint32_t seq);
void dl_step(dl_scene *s, uint32_t buttons);
void dl_render(const dl_scene *s, uint8_t frame[DL_BYTES]);
const char *dl_net_stage(void);
int dl_listen(void);
int dl_listen_port(uint16_t port);
int dl_accept(int fd);
int dl_accept_peer(int fd, char *ipv4, size_t capacity);
int dl_connect(const char *ipv4);
int dl_connect_port(const char *ipv4,uint16_t port);
int dl_io(int fd,void *data,size_t n,bool writing,int timeout_ms);
int dl_exchange(int fd,uint32_t seq,uint32_t buttons,uint8_t frame[DL_BYTES]);
int dl_serve_one(int fd,dl_scene *s,uint8_t frame[DL_BYTES]);
#endif
