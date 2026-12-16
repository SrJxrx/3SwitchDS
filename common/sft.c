#include "sft.h"
#include "link.h"
#include <string.h>
#include <errno.h>
static uint32_t read32(const uint8_t *b) {
    return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
}
static uint16_t read16(const uint8_t *b) { return (uint16_t)(b[0]|(unsigned)b[1]<<8); }
static void write32(uint8_t *b,uint32_t n){for(unsigned i=0;i<4;i++)b[i]=(uint8_t)(n>>(8*i));}
bool dl_sft_parse(const uint8_t h[DL_SFT_HEADER],dl_sft_packet *out){
    if(!h||!out||memcmp(h,"SFTR",4)||read16(h+4)!=2)return false;
    dl_sft_packet p={.flags=read16(h+6),.width=read32(h+8),.height=read32(h+12),
        .age_us=read32(h+16),.length=read32(h+20),.sequence=read32(h+28)};
    unsigned f=p.flags&~DL_SFT_INPUT;
    if(f==0&&p.length==0){*out=p;return true;}
    if(!p.length||p.length>DL_SFT_CAP)return false;
    if(f==DL_SFT_AUDIO){
        if(p.width!=48000||p.height!=2||p.length>65536||p.length%4)return false;
    }else if(f==(DL_SFT_AUDIO|DL_SFT_STATUS)){
        if(p.length<8||p.length>4096)return false;
    }else if(f==(DL_SFT_AUDIO|DL_SFT_REPORT)){
        if(p.length>16384)return false;
    }else {
        unsigned video_flags=DL_SFT_VIDEO|DL_SFT_KEY|DL_SFT_CROP|DL_SFT_MID;
        if(!(f&DL_SFT_VIDEO)||(f&~video_flags)||p.width<16||p.width>1920||
           p.height<16||p.height>1088||p.width%2||p.height%2)return false;
    }
    *out=p;return true;
}
int dl_sft_read(int fd,dl_sft_packet *out,uint8_t *data,size_t capacity){
    uint8_t h[DL_SFT_HEADER];
    if(dl_io(fd,h,sizeof h,false,9000)<0)return -1;
    if(!dl_sft_parse(h,out)||out->length>capacity){errno=EPROTO;return -2;}
    if(out->length&&dl_io(fd,data,out->length,false,5000)<0)return -1;
    return 0;
}
int dl_sft_keyframe(int fd){
    uint8_t req[4]={'S','F','T','K'};
    return dl_io(fd,req,sizeof req,true,1000);
}
static int32_t clamp(int32_t v){return v>32767?32767:v<-32767?-32767:v;}
void dl_sft_pad(uint8_t data[32],bool active,uint64_t buttons,int32_t lx,int32_t ly,int32_t rx,int32_t ry){
    memset(data,0,32);memcpy(data,"SFTI",4);
    if(!active)return;
    write32(data+4,1);write32(data+8,(uint32_t)buttons);write32(data+12,(uint32_t)(buttons>>32));
    write32(data+16,(uint32_t)clamp(lx));write32(data+20,(uint32_t)clamp(ly));
    write32(data+24,(uint32_t)clamp(rx));write32(data+28,(uint32_t)clamp(ry));
}
