#include "dvr.h"
#include "link.h"
#include <string.h>
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int dl_dvr_negotiate(int fd){
    uint8_t hello[10],request[16]={0xaa,0xaa,0xaa,0xaa,'0',0,1,2},answer[72];
    if(dl_io(fd,hello,sizeof hello,false,3000)||memcmp(hello,"SysDVR|0",8)||hello[9]!=0)return -1;
    if(hello[8]!='2'&&hello[8]!='3')return -1;
    request[5]=hello[8];
    if(dl_io(fd,request,sizeof request,true,3000))return -1;
    size_t response_len=hello[8]=='3'?72:4;
    if(dl_io(fd,answer,response_len,false,3000)||le32(answer)!=6)return -1;
    return hello[8]-'0';
}
bool dl_dvr_parse_header(const uint8_t h[18],dl_dvr_header *out){
    if(!h||!out||le32(h)!=UINT32_C(0xcccccccc))return false;
    uint32_t n=le32(h+4);uint8_t meta=h[16];
    /* Request disables replay. Accept data, multi-NAL and error packets only. */
    if(!n||n>DL_DVR_CAP||(meta!=0x05&&meta!=0x15&&meta!=0x21))return false;
    *out=(dl_dvr_header){n,(uint64_t)le32(h+8)|((uint64_t)le32(h+12)<<32),meta};return true;
}
int dl_dvr_read(int fd,dl_dvr_header *out,uint8_t *data,size_t capacity){
    uint8_t h[18];
    if(!out||!data||dl_io(fd,h,sizeof h,false,2500)||!dl_dvr_parse_header(h,out)||out->length>capacity||dl_io(fd,data,out->length,false,2500))return -1;
    return 0;
}
