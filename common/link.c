#include "link.h"
#include <string.h>
static void put(uint8_t *p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(x>>(8*i));}
static uint32_t get(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
void dl_request(uint8_t out[DL_REQ],uint32_t seq,uint32_t buttons){memcpy(out,"DLQ1",4);put(out+4,seq);put(out+8,buttons&DL_MASK);}
bool dl_read_request(const uint8_t in[DL_REQ],uint32_t *seq,uint32_t *buttons){if(memcmp(in,"DLQ1",4)||get(in+8)&~DL_MASK)return false;*seq=get(in+4);*buttons=get(in+8);return true;}
void dl_reply(uint8_t out[DL_REPLY],uint32_t seq){memcpy(out,"DLF1",4);put(out+4,seq);put(out+8,DL_BYTES);}
bool dl_check_reply(const uint8_t in[DL_REPLY],uint32_t seq){return !memcmp(in,"DLF1",4)&&get(in+4)==seq&&get(in+8)==DL_BYTES;}
static int clamp(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
void dl_step(dl_scene *s,uint32_t b){s->x=clamp(s->x+3*((!!(b&DL_RIGHT))-(!!(b&DL_LEFT))),7,DL_W-8);s->y=clamp(s->y+3*((!!(b&DL_DOWN))-(!!(b&DL_UP))),7,DL_H-8);s->color=(b&DL_A)?1:(b&DL_B)?2:0;}
static uint16_t rgb(unsigned r,unsigned g,unsigned b){return (uint16_t)(((r&248)<<8)|((g&252)<<3)|(b>>3));}
void dl_render(const dl_scene *s,uint8_t frame[DL_BYTES]){for(int y=0;y<DL_H;y++)for(int x=0;x<DL_W;x++){uint16_t c=rgb(15,30+(unsigned)y/3,50+(unsigned)x/5);if(x%16==0||y%15==0)c=rgb(29,58,79);if(x<2||x>=DL_W-2||y<2||y>=DL_H-2)c=rgb(85,145,170);if(x>=s->x-6&&x<=s->x+6&&y>=s->y-6&&y<=s->y+6)c=s->color==1?rgb(255,120,64):s->color==2?rgb(120,100,255):rgb(90,240,160);size_t i=2*((size_t)y*DL_W+x);frame[i]=(uint8_t)c;frame[i+1]=(uint8_t)(c>>8);}}
