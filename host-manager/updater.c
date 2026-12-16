/* SPDX-License-Identifier: GPL-2.0-only
 * 3SwitchDS release updater. TLS download pattern inspired by the GPL-2.0
 * Switch Frame Tap manager; explicit package whitelist and staged rollback.
 */
#include <switch.h>
#include <switch/crypto/sha256.h>
#include <curl/curl.h>
#include <jansson.h>
#include <minizip/unzip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <ctype.h>
#include "updater.h"
#define API "https://api.github.com/repos/SrJxrx/3SwitchDS/releases?per_page=10"
#define PREFIX "https://github.com/SrJxrx/3SwitchDS/releases/download/"
#define LIMIT (32u*1024u*1024u)
#define CONFIG "sdmc:/config/3switchds"
#define ZIP CONFIG "/update.zip.part"
#define MARKER CONFIG "/update-incomplete"
#define FLAG "sdmc:/atmosphere/contents/4200000000035D51/flags/boot2.flag"
static const char *const paths[]={
    "atmosphere/contents/4200000000035D50/exefs.nsp",
    "atmosphere/contents/4200000000035D51/exefs.nsp",
    "switch/3switchds/3SwitchDS.nro",
    "switch/3switchds/LEEME.md",
    "switch/3switchds/LICENSE.txt",
    "switch/3switchds/NOTICE.txt",
    "switch/3switchds/FONT-LICENSE.txt"
};
#define COUNT (sizeof paths/sizeof paths[0])
typedef struct { FILE *f; char *buf; size_t len,limit; UpdateProgress progress; void *arg; } Sink;
static bool exists(const char *p){struct stat s;return stat(p,&s)==0;}
static void error(char *err,size_t cap,const char *msg){snprintf(err,cap,"%s",msg);}
static size_t write_data(char *ptr,size_t s,size_t n,void *arg){
    Sink *d=arg;if(s&&n>SIZE_MAX/s)return 0;size_t k=s*n;
    if(k>d->limit-d->len)return 0;
    if(d->f){if(fwrite(ptr,1,k,d->f)!=k)return 0;}
    else{char *b=realloc(d->buf,d->len+k+1);if(!b)return 0;d->buf=b;memcpy(b+d->len,ptr,k);b[d->len+k]=0;}
    d->len+=k;return k;
}
static int progress_cb(void *arg,curl_off_t total,curl_off_t now,curl_off_t ut,curl_off_t un){
    (void)ut;(void)un;Sink *d=arg;char msg[80];
    if(!d->progress)return 0;
    if(total>0)snprintf(msg,sizeof msg,"Downloading from GitHub... %u%%",(unsigned)(now*100/total));
    else snprintf(msg,sizeof msg,"Connecting to GitHub...");
    return d->progress(msg,d->arg)?0:1;
}
static bool request(const char *url,Sink *d,char *err,size_t cap){
    CURL *c=curl_easy_init();if(!c){error(err,cap,"Could not start HTTPS.");return false;}
    curl_easy_setopt(c,CURLOPT_URL,url);
    curl_easy_setopt(c,CURLOPT_USERAGENT,"3SwitchDS-Host/" HOST_RELEASE);
    curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,1L);
    curl_easy_setopt(c,CURLOPT_MAXREDIRS,5L);
    curl_easy_setopt(c,CURLOPT_PROTOCOLS,(long)CURLPROTO_HTTPS);
    curl_easy_setopt(c,CURLOPT_REDIR_PROTOCOLS,(long)CURLPROTO_HTTPS);
    curl_easy_setopt(c,CURLOPT_SSL_VERIFYPEER,1L);
    curl_easy_setopt(c,CURLOPT_SSL_VERIFYHOST,2L);
    curl_easy_setopt(c,CURLOPT_FAILONERROR,1L);
    curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,15L);
    curl_easy_setopt(c,CURLOPT_TIMEOUT,120L);
    curl_easy_setopt(c,CURLOPT_LOW_SPEED_LIMIT,128L);
    curl_easy_setopt(c,CURLOPT_LOW_SPEED_TIME,20L);
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,write_data);
    curl_easy_setopt(c,CURLOPT_WRITEDATA,d);
    curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,progress_cb);
    curl_easy_setopt(c,CURLOPT_XFERINFODATA,d);
    curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);
    CURLcode rc=curl_easy_perform(c);
    if(rc!=CURLE_OK)snprintf(err,cap,"Download failed: %s",curl_easy_strerror(rc));
    curl_easy_cleanup(c);return rc==CURLE_OK;
}
static bool net_up(char *err,size_t cap){
    if(R_FAILED(socketInitializeDefault())){error(err,cap,"Network unavailable.");return false;}
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK){socketExit();error(err,cap,"HTTPS unavailable.");return false;}
    return true;
}
static void net_down(void){curl_global_cleanup();socketExit();}
static int version(const char *s){
    unsigned a,b,c;char extra;
    if(!s)return -1;if(*s=='v')s++;
    if(sscanf(s,"%u.%u.%u%c",&a,&b,&c,&extra)!=3||a>99||b>99||c>999)return -1;
    return (int)(a*100000+b*1000+c);
}
static bool valid_hash(const char *h){
    if(!h||strlen(h)!=71||strncmp(h,"sha256:",7))return false;
    for(unsigned i=7;i<71;i++)if(!isxdigit((unsigned char)h[i]))return false;
    return true;
}
int update_check(HostUpdate *out,char *err,size_t cap,UpdateProgress progress,void *arg){
    memset(out,0,sizeof(*out));if(!net_up(err,cap))return -1;
    Sink d={.limit=1024u*1024u,.progress=progress,.arg=arg};
    bool ok=request(API,&d,err,cap);net_down();
    if(!ok){free(d.buf);return -1;}
    json_error_t je;json_t *root=d.buf?json_loadb(d.buf,d.len,0,&je):NULL;free(d.buf);
    if(!json_is_array(root)){if(root)json_decref(root);error(err,cap,"Invalid release response.");return -1;}
    int best=version(HOST_RELEASE);bool found=false;
    for(size_t i=0;i<json_array_size(root);i++){
        json_t *rel=json_array_get(root,i);if(json_is_true(json_object_get(rel,"draft")))continue;
        const char *tag=json_string_value(json_object_get(rel,"tag_name"));
        int v=version(tag);if(v<=best||!tag||strlen(tag)>=sizeof out->tag)continue;
        json_t *assets=json_object_get(rel,"assets");
        for(size_t j=0;j<json_array_size(assets);j++){
            json_t *a=json_array_get(assets,j);
            const char *name=json_string_value(json_object_get(a,"name"));
            const char *url=json_string_value(json_object_get(a,"browser_download_url"));
            const char *hash=json_string_value(json_object_get(a,"digest"));
            json_int_t size=json_integer_value(json_object_get(a,"size"));
            if(!name||strcmp(name,"3SwitchDS-Switch.zip")||!url||!valid_hash(hash)||size<1024||size>LIMIT)continue;
            char expected[256];snprintf(expected,sizeof expected,PREFIX "%s/3SwitchDS-Switch.zip",tag);
            if(strcmp(expected,url))continue;
            snprintf(out->tag,sizeof out->tag,"%s",tag);snprintf(out->url,sizeof out->url,"%s",url);
            memcpy(out->hash,hash+7,64);out->hash[64]=0;out->size=(uint32_t)size;
            best=v;found=true;break;
        }
    }
    json_decref(root);
    return found?1:0;
}
static bool verify(const HostUpdate *u){
    FILE *f=fopen(ZIP,"rb");if(!f)return false;
    static unsigned char buf[32768];unsigned char h[32];char hex[65];
    Sha256Context ctx;sha256ContextCreate(&ctx);
    size_t n,total=0;while((n=fread(buf,1,sizeof buf,f))>0){total+=n;sha256ContextUpdate(&ctx,buf,n);}
    bool ok=!ferror(f)&&total==u->size;fclose(f);
    sha256ContextGetHash(&ctx,h);for(unsigned i=0;i<32;i++)snprintf(hex+2*i,3,"%02x",h[i]);
    return ok&&strcasecmp(hex,u->hash)==0;
}
static void path(char *dst,size_t cap,unsigned i,const char *suffix){snprintf(dst,cap,"sdmc:/%s%s",paths[i],suffix);}
static void clean_parts(void){for(unsigned i=0;i<COUNT;i++){char p[160];path(p,sizeof p,i,".3swds-part");remove(p);}}
static bool extract(char *err,size_t cap){
    unzFile z=unzOpen(ZIP);if(!z){error(err,cap,"Invalid update archive.");return false;}
    static char buf[32768];bool ok=true;
    for(unsigned i=0;i<COUNT&&ok;i++){
        char tmp[160];path(tmp,sizeof tmp,i,".3swds-part");
        unz_file_info fi={0};
        if(unzLocateFile(z,paths[i],1)!=UNZ_OK||unzGetCurrentFileInfo(z,&fi,NULL,0,NULL,0,NULL,0)!=UNZ_OK||
            !fi.uncompressed_size||fi.uncompressed_size>LIMIT||unzOpenCurrentFile(z)!=UNZ_OK){ok=false;break;}
        FILE *f=fopen(tmp,"wb");int n=0;size_t total=0;
        if(!f)ok=false;
        else {
            while((n=unzReadCurrentFile(z,buf,sizeof buf))>0){total+=(size_t)n;if(total>fi.uncompressed_size||fwrite(buf,1,(size_t)n,f)!=(size_t)n){ok=false;break;}}
            if(n<0||total!=fi.uncompressed_size)ok=false;
            if(fclose(f)!=0)ok=false;
        }
        if(unzCloseCurrentFile(z)!=UNZ_OK)ok=false;
    }
    unzClose(z);
    if(!ok)error(err,cap,"Package missing/corrupt files or SD write failed.");
    return ok;
}
/* Ready-to-boot flag remains absent even after a failed/interrupted update.
 * Do not alter configs, upstream Frame Tap, other sysmodules, or boot flags.
 * Backups remain beside the installed files for manual recovery. */
static bool commit(char *err,size_t cap){
    bool prior[COUNT]={0},saved[COUNT]={0},committed[COUNT]={0};
    if(exists(FLAG)){error(err,cap,"Disable auto-start and reboot before updating.");return false;}
    if(exists(MARKER)){error(err,cap,"Previous install incomplete. Recover backups first.");return false;}
    FILE *marker=fopen(MARKER,"wb");
    if(!marker){error(err,cap,"Could not create update recovery marker.");return false;}
    if(fclose(marker)!=0){error(err,cap,"Could not save update recovery marker.");return false;}
    for(unsigned i=0;i<COUNT;i++){
        char dst[160],bak[160],part[160];path(dst,sizeof dst,i,"");path(bak,sizeof bak,i,".3swds-backup");path(part,sizeof part,i,".3swds-part");
        prior[i]=exists(dst);
        if(prior[i]){
            if(exists(bak)&&remove(bak)!=0)goto rollback;
            if(rename(dst,bak)!=0)goto rollback;
            saved[i]=true;
        }
        if(rename(part,dst)!=0)goto rollback;
        committed[i]=true;
    }
    if(remove(MARKER)!=0){error(err,cap,"Files installed, recovery marker remains. Keep auto-start OFF.");return false;}
    return true;
rollback:
    {
        bool restored=true;
        for(unsigned j=COUNT;j-->0;){
            char dst[160],bak[160];path(dst,sizeof dst,j,"");path(bak,sizeof bak,j,".3swds-backup");
            if(committed[j]&&remove(dst)!=0)restored=false;
            if(saved[j]&&rename(bak,dst)!=0)restored=false;
        }
        if(restored&&remove(MARKER)!=0)restored=false;
        error(err,cap,restored?"Install failed; previous files restored.":"Restore failed; keep auto-start OFF, check backups.");
        return false;
    }
}
bool update_install(const HostUpdate *u,char *err,size_t cap,UpdateProgress progress,void *arg){
    if(!u->size||u->size>LIMIT||exists(FLAG)){error(err,cap,"Disable auto-start and reboot before updating.");return false;}
    mkdir("sdmc:/config",0777);mkdir(CONFIG,0777);remove(ZIP);clean_parts();
    if(!net_up(err,cap))return false;
    FILE *f=fopen(ZIP,"wb");if(!f){net_down();error(err,cap,"Could not write to SD.");return false;}
    Sink d={.f=f,.limit=u->size,.progress=progress,.arg=arg};
    bool ok=request(u->url,&d,err,cap);
    if(fclose(f)!=0){error(err,cap,"SD write failed.");ok=false;}
    net_down();
    if(ok&&(!progress||progress("Verifying SHA-256...",arg))){ok=verify(u);if(!ok)error(err,cap,"SHA-256 verification failed.");}
    else if(ok){error(err,cap,"Update cancelled.");ok=false;}
    if(ok&&(!progress||progress("Staging verified package...",arg)))ok=extract(err,cap);
    else if(ok){error(err,cap,"Update cancelled.");ok=false;}
    if(ok&&(!progress||progress("Installing backed-up files...",arg)))ok=commit(err,cap);
    else if(ok){error(err,cap,"Update cancelled.");ok=false;}
    clean_parts();remove(ZIP);return ok;
}
