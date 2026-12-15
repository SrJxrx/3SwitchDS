#include "h264.h"
#include <string.h>
/* Locate Annex B start codes. The returned span excludes the prefix. */
static bool prefix(const uint8_t *p,size_t n,size_t start,size_t *at,size_t *size){
    for(size_t i=start;i<n && n-i>=3;i++){
        if(p[i] || p[i+1])continue;
        if(p[i+2]==1){*at=i;*size=3;return true;}
        if(n-i>=4 && p[i+2]==0 && p[i+3]==1){*at=i;*size=4;return true;}
    }
    return false;
}
bool dl_next_nal(const uint8_t *p,size_t n,size_t *cursor,dl_nal *out){
    if(!p||!cursor||!out||*cursor>n)return false;
    size_t a,k;
    while(prefix(p,n,*cursor,&a,&k)){
        size_t start=a+k,end=n,next,ignored;
        if(prefix(p,n,start,&next,&ignored))end=next;
        *cursor=end;
        while(end>start&&p[end-1]==0)end--;
        if(end<=start)continue;
        if(p[start]&0x80)return false;
        *out=(dl_nal){p+start,end-start,p[start]&31u};
        return true;
    }
    *cursor=n;return false;
}
typedef struct { uint8_t data[1024];size_t len,pos;bool ok; } bits;
static uint32_t read_bits(bits *b,unsigned n){
    if(!b->ok||n>32||b->pos>b->len*8||n>b->len*8-b->pos){b->ok=false;return 0;}
    uint32_t v=0;while(n--){size_t i=b->pos++;v=(v<<1)|((b->data[i/8]>>(7-i%8))&1u);}return v;
}
static uint32_t ue(bits *b){
    unsigned zeros=0;
    while(b->ok && read_bits(b,1)==0){if(++zeros>30){b->ok=false;return 0;}}
    if(!b->ok)return 0;
    return ((UINT32_C(1)<<zeros)-1)+read_bits(b,zeros);
}
static int32_t se(bits *b){uint32_t v=ue(b);return v&1?(int32_t)((v+1)/2):-(int32_t)(v/2);}
static bool extended(unsigned p){
    switch(p){case 44:case 83:case 86:case 100:case 110:case 118:case 122:case 128:case 134:case 135:case 138:case 139:case 144:case 244:return true;default:return false;}
}
bool dl_parse_sps(const uint8_t *p,size_t n,dl_sps *out){
    if(!p||!out||n<5||n>1024||(p[0]&0x9f)!=7)return false;
    bits b={.ok=true};
    unsigned zeros=0;
    for(size_t i=1;i<n;i++){
        if(zeros>=2&&p[i]==3){if(i+1>=n||p[i+1]>3)return false;zeros=0;continue;}
        b.data[b.len++]=p[i];zeros=p[i]==0?zeros+1:0;
    }
    dl_sps s={0};
    s.profile=read_bits(&b,8);read_bits(&b,8);s.level=read_bits(&b,8);
    if(ue(&b)>31)return false;
    s.chroma=1;s.bit_depth=8;unsigned separate=0;
    if(extended(s.profile)){
        s.chroma=ue(&b);if(s.chroma>3)return false;
        if(s.chroma==3)separate=read_bits(&b,1);
        unsigned luma=ue(&b),chroma=ue(&b);if(luma>6||chroma>6)return false;
        s.bit_depth=8+luma;read_bits(&b,1);
        if(read_bits(&b,1)){
            for(unsigned i=0;i<(s.chroma==3?12u:8u);i++){
                if(!read_bits(&b,1))continue;
                int last=8,next=8;
                for(unsigned j=0;j<(i<6?16u:64u);j++){
                    if(next){int delta=se(&b);next=(last+delta)%256;if(next<0)next+=256;}
                    if(next)last=next;
                }
            }
        }
    }
    if(ue(&b)>12)return false; // log2_max_frame_num_minus4
    unsigned poc=ue(&b);
    if(poc==0){if(ue(&b)>12)return false;}
    else if(poc==1){
        read_bits(&b,1);se(&b);se(&b);
        unsigned cycle=ue(&b);if(cycle>255)return false;
        for(unsigned i=0;i<cycle;i++)se(&b);
    }else if(poc!=2)return false;
    s.refs=ue(&b);if(s.refs>32)return false;
    read_bits(&b,1);unsigned wx=ue(&b),hy=ue(&b);
    if(wx>511||hy>511)return false;
    s.progressive=read_bits(&b,1)!=0;
    if(!s.progressive)read_bits(&b,1);
    read_bits(&b,1);
    unsigned left=0,right=0,top=0,bottom=0;
    if(read_bits(&b,1)){left=ue(&b);right=ue(&b);top=ue(&b);bottom=ue(&b);}
    if(!b.ok||left>8192||right>8192||top>8192||bottom>8192)return false;
    unsigned ch=separate?0:s.chroma,fx=(ch==1||ch==2)?2:1,fy=(ch==1?2:1)*(s.progressive?1:2);
    s.coded_width=16*(wx+1);s.coded_height=16*(hy+1)*(s.progressive?1:2);
    unsigned cropx=(left+right)*fx,cropy=(top+bottom)*fy;
    if(cropx>=s.coded_width||cropy>=s.coded_height)return false;
    s.width=s.coded_width-cropx;s.height=s.coded_height-cropy;*out=s;return true;
}
