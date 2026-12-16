#include <3ds.h>
#include <curl/curl.h>
#include <mbedtls/sha256.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "version.h"
#include "cia-build/ca_bundle.h"

#define UPDATE_BASE "https://raw.githubusercontent.com/SrJxrx/3SwitchDS/main/updates/"
#define CHECK_FILE "sdmc:/3ds/DualLink/last_update_check"
#define MAX_CIA (8u*1024u*1024u)
#define TITLE_ID UINT64_C(0x000400000F7D4200)

typedef struct { unsigned char *data; size_t cap,used; } Buffer;
static size_t write_body(char *data,size_t size,size_t nmemb,void *arg){
    Buffer *b=arg;
    if(size && nmemb>SIZE_MAX/size)return 0;
    size_t n=size*nmemb;
    if(n>b->cap-b->used)return 0;
    memcpy(b->data+b->used,data,n);b->used+=n;return n;
}
/* No redirects, no insecure TLS fallback, no credentials. The HTTPS
 * endpoint is fixed to this project's public repository. */
static bool get_https(const char *url,Buffer *body,long timeout){
    CURL *curl=curl_easy_init();
    if(!curl)return false;
    struct curl_blob ca={(void*)dl_ca_bundle,sizeof dl_ca_bundle,CURL_BLOB_NOCOPY};
    CURLcode rc=CURLE_OK;
    #define OPT(k,v) do { if(rc==CURLE_OK)rc=curl_easy_setopt(curl,k,v); } while(0)
    OPT(CURLOPT_URL,url);OPT(CURLOPT_PROTOCOLS_STR,"https");
    OPT(CURLOPT_FOLLOWLOCATION,0L);OPT(CURLOPT_SSL_VERIFYPEER,1L);
    OPT(CURLOPT_SSL_VERIFYHOST,2L);OPT(CURLOPT_CAINFO_BLOB,&ca);
    OPT(CURLOPT_CONNECTTIMEOUT_MS,4000L);OPT(CURLOPT_TIMEOUT_MS,timeout);
    OPT(CURLOPT_NOSIGNAL,1L);OPT(CURLOPT_USERAGENT,"3SwitchDS/" DL_CIA_VERSION_TEXT);
    OPT(CURLOPT_FAILONERROR,1L);OPT(CURLOPT_WRITEFUNCTION,write_body);
    OPT(CURLOPT_WRITEDATA,body);OPT(CURLOPT_MAXFILESIZE_LARGE,(curl_off_t)body->cap);
    #undef OPT
    if(rc==CURLE_OK)rc=curl_easy_perform(curl);
    long code=0;curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&code);
    if(rc!=CURLE_OK)printf("HTTPS: %s\n",curl_easy_strerror(rc));
    curl_easy_cleanup(curl);
    return rc==CURLE_OK&&code==200;
}
static void screen(void){
    u8 *fb=gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);
    if(fb)GSPGPU_FlushDataCache(fb,320u*240u*2u);
    gfxScreenSwapBuffers(GFX_BOTTOM,false);
    gspWaitForVBlank();
}
static bool confirm(void){
    screen();
    while(aptMainLoop()){
        hidScanInput();u32 down=hidKeysDown();
        if(down&KEY_A)return true;
        if(down&(KEY_B|KEY_START))return false;
        gspWaitForVBlank();
    }
    return false;
}
static void acknowledge(void){
    printf("\nA / B: return\n");(void)confirm();
}
static bool due(void){
    u64 last=0,now=osGetTime();
    FILE *file=fopen(CHECK_FILE,"rb");
    if(file){(void)fread(&last,sizeof last,1,file);fclose(file);}
    return !last||now<last||now-last>=86400000ull;
}
static void checked(void){
    mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/DualLink",0777);
    FILE *file=fopen(CHECK_FILE,"wb");if(file){u64 now=osGetTime();(void)fwrite(&now,sizeof now,1,file);fclose(file);}
}
static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint64_t le64(const unsigned char *p){return (uint64_t)le32(p)|((uint64_t)le32(p+4)<<32);}
static uint32_t be32(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static uint64_t be64(const unsigned char *p){return (uint64_t)be32(p)<<32|be32(p+4);}
static uint64_t align64(uint64_t n){return (n+63u)&~UINT64_C(63);}
static bool valid_title(const unsigned char *p,size_t size){
    if(size<0x2020||le32(p)!=0x2020)return false;
    uint64_t tmd=align64(le32(p))+align64(le32(p+8))+align64(le32(p+12));
    uint64_t tmd_size=le32(p+16),off=tmd+align64(tmd_size);
    if(tmd+4>size||tmd+tmd_size>size||off+0x120>size||le64(p+24)==0)return false;
    unsigned sig=be32(p+tmd),body;
    switch(sig){
        case 0x10000:case 0x10003:body=0x240;break;
        case 0x10001:case 0x10004:body=0x140;break;
        case 0x10002:case 0x10005:body=0x80;break;
        default:return false;
    }
    if(body+0x54>tmd_size||be64(p+tmd+body+0x4c)!=TITLE_ID)return false;
    return !memcmp(p+off+0x100,"NCCH",4)&&le64(p+off+0x118)==TITLE_ID;
}
static bool matches_sha(const unsigned char *p,size_t size,const char *expected){
    unsigned char digest[32];
    if(mbedtls_sha256_ret(p,size,digest,0))return false;
    char actual[65];for(unsigned i=0;i<32;i++)snprintf(actual+2*i,3,"%02x",digest[i]);
    return strcmp(actual,expected)==0;
}
static Result install_cia(const unsigned char *data,size_t size){
    Result rc=amInit();
    if(R_FAILED(rc))return rc;
    Handle handle=0;
    rc=AM_StartCiaInstall(MEDIATYPE_SD,&handle);
    if(R_FAILED(rc)){amExit();return rc;}
    for(size_t off=0;off<size;){
        u32 n=(u32)((size-off)>65536?65536:(size-off)),written=0;
        rc=FSFILE_Write(handle,&written,off,data+off,n,0);
        if(R_FAILED(rc)||written!=n){
            if(R_SUCCEEDED(rc))rc=-1;
            AM_CancelCIAInstall(handle);amExit();return rc;
        }
        off+=n;
    }
    /* This API takes ownership of the handle, including on an AM error.
     * Never delete the old title or attempt a forced overwrite. */
    rc=AM_FinishCiaInstall(handle);amExit();return rc;
}
/* Returns true only after an installation succeeded; caller exits to HOME.
 * Automatic check is at most daily. Installation always requires A. */
bool dl_update(bool manual){
    if(!manual&&!due())return false;
    checked();
    consoleClear();printf("3SwitchDS " DL_CIA_VERSION_TEXT "\nChecking for updates...\n");screen();
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK){
        if(manual){printf("TLS initialization failed\n");acknowledge();}return false;
    }
    unsigned char manifest[512]={0};Buffer b={manifest,sizeof manifest-1,0};
    bool ok=get_https(UPDATE_BASE "latest.txt",&b,7000L);
    unsigned version=0,size=0;char hash[65]={0},extra;
    if(!ok||sscanf((char*)manifest,"DLUP1 %u %u %64[0-9a-f] %c",&version,&size,hash,&extra)!=3||
       strlen(hash)!=64||!size||size>MAX_CIA||version>999999){
        curl_global_cleanup();
        if(manual){printf("No valid update manifest.\nTry later or use GitHub.\n");acknowledge();}return false;
    }
    if(version<=DL_CIA_VERSION){
        curl_global_cleanup();
        if(manual){printf("Already up to date.\n");acknowledge();}return false;
    }
    printf("New version %u (%u KiB)\nA: download and install\nB: not now\n",version,(size+1023)/1024);
    if(!confirm()){curl_global_cleanup();return false;}
    char url[256];snprintf(url,sizeof url,UPDATE_BASE "3SwitchDS-%u.cia",version);
    unsigned char *data=malloc(size);
    if(!data){curl_global_cleanup();printf("Not enough memory\n");acknowledge();return false;}
    Buffer cia={data,size,0};printf("Downloading verified CIA...\n");screen();
    ok=get_https(url,&cia,45000L);
    curl_global_cleanup();
    if(!ok||cia.used!=size||!matches_sha(data,size,hash)||!valid_title(data,size)){
        free(data);printf("Update rejected (hash/title/size)\n");acknowledge();return false;
    }
    printf("Verified. Installing to SD...\n");screen();
    Result rc=install_cia(data,size);
    if(R_FAILED(rc)){
        /* Preserve a validated CIA for manual installation if running-title
         * replacement isn't allowed by this console. */
        FILE *fallback=fopen("sdmc:/3ds/DualLink/DualLink-update.cia","wb");
        bool saved=false;
        if(fallback){saved=fwrite(data,1,size,fallback)==size; if(fclose(fallback)!=0)saved=false;}
        if(!saved)remove("sdmc:/3ds/DualLink/DualLink-update.cia");
        free(data);
        printf("Install failed: %08lx\n",(unsigned long)rc);
        if(saved)printf("Verified CIA saved to:\n/3ds/DualLink/DualLink-update.cia\n");
        acknowledge();return false;
    }
    free(data);printf("Installed! Return to HOME,\nthen reopen 3SwitchDS.\nA: exit\n");(void)confirm();return true;
}

