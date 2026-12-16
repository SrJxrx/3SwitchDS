#ifndef DL_HOST_SETTINGS_H
#define DL_HOST_SETTINGS_H
#include <3ds.h>
#include <arpa/inet.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>

#define HOST_PATH "/3ds/DualLink/host.txt"
#define HOST_STDIO "sdmc:" HOST_PATH
static bool host_valid(const char *text) {
    struct in_addr parsed;
    return text && text[0] && inet_pton(AF_INET,text,&parsed)==1 &&
           parsed.s_addr != 0 && parsed.s_addr != INADDR_NONE;
}
static bool host_read(char out[16]){
    char buf[32]={0};
    FS_Archive archive;
    bool read_ok=false;
    if(R_SUCCEEDED(FSUSER_OpenArchive(&archive,ARCHIVE_SDMC,fsMakePath(PATH_EMPTY,"")))){
        Handle file=0;
        if(R_SUCCEEDED(FSUSER_OpenFile(&file,archive,fsMakePath(PATH_ASCII,HOST_PATH),FS_OPEN_READ,0))){
            u32 n=0;
            read_ok=R_SUCCEEDED(FSFILE_Read(file,&n,0,buf,sizeof(buf)-1))&&n>0;
            FSFILE_Close(file);
        }
        FSUSER_CloseArchive(archive);
    }
    if(!read_ok){
        FILE *f=fopen(HOST_STDIO,"r");
        if(f){read_ok=fgets(buf,sizeof(buf),f)!=NULL;fclose(f);}
    }
    if(!read_ok)return false;
    buf[strcspn(buf,"\r\n")]=0;
    if(!host_valid(buf)||strlen(buf)>=16)return false;
    memcpy(out,buf,strlen(buf)+1);
    return true;
}
static bool host_write(const char *value){
    if(!host_valid(value))return false;
    char check[16]={0};
    if(host_read(check)&&!strcmp(check,value))return true;
    char buf[18]={0};
    int n=snprintf(buf,sizeof(buf),"%s\n",value);
    FS_Archive archive;bool written=false;
    if(R_SUCCEEDED(FSUSER_OpenArchive(&archive,ARCHIVE_SDMC,fsMakePath(PATH_EMPTY,"")))){
        FSUSER_CreateDirectory(archive,fsMakePath(PATH_ASCII,"/3ds"),0);
        FSUSER_CreateDirectory(archive,fsMakePath(PATH_ASCII,"/3ds/DualLink"),0);
        Handle file=0;
        if(R_SUCCEEDED(FSUSER_OpenFile(&file,archive,fsMakePath(PATH_ASCII,HOST_PATH),FS_OPEN_WRITE|FS_OPEN_CREATE,0))){
            u32 size=0;
            written=R_SUCCEEDED(FSFILE_SetSize(file,(u64)n))&&
                R_SUCCEEDED(FSFILE_Write(file,&size,0,buf,(u32)n,FS_WRITE_FLUSH))&&size==(u32)n;
            if(R_FAILED(FSFILE_Close(file)))written=false;
        }
        FSUSER_CloseArchive(archive);
    }
    if(!written){
        mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/DualLink",0777);
        FILE *f=fopen(HOST_STDIO,"wb");
        if(f){written=fwrite(buf,1,(size_t)n,f)==(size_t)n;if(fclose(f)!=0)written=false;}
    }
    return written&&host_read(check)&&!strcmp(check,value);
}
#endif
