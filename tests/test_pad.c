#include "pad.h"
#include "sft.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    assert(dl_axis(0,24)==0 && dl_axis(24,24)==0 && dl_axis(-24,24)==0);
    assert(dl_axis(25,24)>0 && dl_axis(25,24)<300);
    assert(dl_axis(150,24)==32767 && dl_axis(-160,24)==-32767);
    for(int i=-30;i<=30;i++)assert(dl_axis(i,30)==0);
    for(int i=0;i<=150;i++)assert(dl_axis(i,24)==-dl_axis(-i,24));
    unsigned char packet[32];dl_sft_pad(packet,false,~0ull,32767,-32767,1,1);
    assert(!memcmp(packet,"SFTI",4));
    for(size_t i=4;i<sizeof(packet);i++)assert(packet[i]==0);
    dl_sft_pad(packet,true,0,dl_axis(10,24),dl_axis(-20,24),dl_axis(29,30),dl_axis(-30,30));
    assert(packet[4]==1);
    for(size_t i=8;i<sizeof(packet);i++)assert(packet[i]==0);
    puts("PASS: dead zones, symmetry, saturation, explicit neutral and detach packets");
}
