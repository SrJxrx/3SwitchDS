/* Host-side validation against DualLink's actual H.264 parser. */
#include "h264.h"
#include <stdio.h>
#include <stdint.h>
int main(int argc,char **argv) {
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"rb");
    if(!f)return 2;
    uint8_t data[1024];
    size_t n=fread(data,1,sizeof data,f);
    int more=fgetc(f);fclose(f);
    if(more!=EOF||!n)return 3;
    dl_nal nal;dl_sps s={0};size_t cursor=0;
    unsigned count_sps=0,count_pps=0;
    while(dl_next_nal(data,n,&cursor,&nal)){
        if(nal.type==7){
            if(!dl_parse_sps(nal.data,nal.size,&s))return 4;
            count_sps++;
        }else if(nal.type==8)count_pps++;
    }
    if(count_sps!=1||count_pps!=1||s.width!=512||s.height!=288||
       s.coded_width!=512||s.coded_height!=288||s.profile!=77||
       s.level!=30||s.refs!=1||!s.progressive||s.chroma!=1||s.bit_depth!=8)return 5;
    printf("DualLink parser accepts %ux%u Main profile level 3.0, %u ref\n",s.width,s.height,s.refs);
    return 0;
}
