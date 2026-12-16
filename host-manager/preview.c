/* Desktop renderer and layout smoke test. */
#include "ui.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
    assert(ui_hit(100,450)==UI_STREAM);
    assert(ui_hit(800,450)==UI_BOOT);
    assert(ui_hit(100,690)==UI_REFRESH);
    assert(ui_hit(1200,690)==UI_EXIT);
    assert(ui_hit(640,450)==UI_NONE);
    if(argc<2)return 0;
    uint32_t *pixels=calloc(UI_W*UI_H,sizeof *pixels);assert(pixels);
    UiState s={.installed=true,.boot=true,.ready=true,.enabled=true,.viewer=true,.network=true,.pm_ok=true};
    strcpy(s.ip,"192.168.18.249");strcpy(s.launcher,"started");strcpy(s.live,"Live: 512 x 288  /  29.8 fps");
    if(argc>2){s.ready=s.boot=s.viewer=false;strcpy(s.launcher,"Not recorded yet");s.live[0]=0;}
    ui_draw(pixels,UI_W,&s);
    FILE *f=fopen(argv[1],"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",UI_W,UI_H);
    for(int i=0;i<UI_W*UI_H;i++){unsigned p=pixels[i];unsigned char rgb[]={p&255,(p>>8)&255,(p>>16)&255};fwrite(rgb,1,3,f);}
    fclose(f);free(pixels);
    return 0;
}
