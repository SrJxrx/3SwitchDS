#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "link.h"
#include "dvr.h"
#include "h264.h"
void dl_probe(const char *ip){
    printf("SysDVR TCP probe %s:9911\n",ip);
    int fd=dl_connect_port(ip,DL_DVR_PORT);
    if(fd<0){printf("Connection failed.\n");return;}
    int version=dl_dvr_negotiate(fd);
    if(version<0){printf("Handshake failed.\n");close(fd);return;}
    printf("Protocol 0%d accepted.\n",version);
    uint8_t *buffer=malloc(DL_DVR_CAP);
    if(!buffer){printf("No memory.\n");close(fd);return;}
    unsigned packets=0,idr=0,sps_count=0,errors=0;uint64_t bytes=0;
    dl_sps last={0};bool got_sps=false;u64 start=osGetTime(),last_ui=0;
    while(aptMainLoop()&&packets<1024&&osGetTime()-start<15000){
        hidScanInput();if(hidKeysHeld()&KEY_SELECT)break;
        dl_dvr_header header;
        if(dl_dvr_read(fd,&header,buffer,DL_DVR_CAP)<0){printf("\nNo packets or invalid stream.\n");break;}
        packets++;bytes+=header.length;
        if(header.kind==0x21){errors++;if(header.length>=8){unsigned code=buffer[4]|(unsigned)buffer[5]<<8|(unsigned)buffer[6]<<16|(unsigned)buffer[7]<<24;printf("Capture error: 0x%08x\n",code);}break;}
        size_t cursor=0;dl_nal nal;
        while(dl_next_nal(buffer,header.length,&cursor,&nal)){
            if(nal.type==7&&dl_parse_sps(nal.data,nal.size,&last)){sps_count++;got_sps=true;}
            if(nal.type==5)idr++;
        }
        u64 t=osGetTime();if(t-last_ui>=1000){
            last_ui=t;consoleClear();printf("SysDVR 0%d video probe\nSELECT: stop\n",version);
            if(got_sps)printf("%ux%u (coded %ux%u)\nprofile %u, level %u\nrefs %u, chroma %u, depth %u\n",last.width,last.height,last.coded_width,last.coded_height,last.profile,last.level,last.refs,last.chroma,last.bit_depth);
            else printf("Waiting for SPS...\n");
            printf("Packets %u | IDR %u | SPS %u\nErrors %u | Bytes %llu\nNo hardware decoding in probe.\n",packets,idr,sps_count,errors,(unsigned long long)bytes);
        }
        gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
    }
    printf("End: %u packets, %u IDRs.\n",packets,idr);
    if(got_sps)printf("Final SPS: %ux%u p%u L%u\n",last.width,last.height,last.profile,last.level);
    close(fd);free(buffer);
}
