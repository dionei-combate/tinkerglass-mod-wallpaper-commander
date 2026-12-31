/* Runtime gate for the exact audited N3 / flat Tinkerglass build. */
#define _GNU_SOURCE 1
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "tg_contract.h"
#include "tgc.h"
#define BGL_CORE "0.5.0-dev-225afd69"
#define BGL_BG_VERSION "4.7.0"
#define BGL_MOD_ID "wallpaper_commander"
#define BGL_CURRENT_VER "0.1.0"
struct bgl_runtime {int cfg,bg,own;};
static void bgl_runtime_close(struct bgl_runtime *r){
    if(r->cfg>=0)close(r->cfg);
    if(r->bg>=0)close(r->bg);
    if(r->own>=0)close(r->own);
    *r=(struct bgl_runtime){.cfg=-1,.bg=-1,.own=-1};
}
static int bgl_index_ok(const char *text){
    int flat=0,version=0,sdk=0,bg=0,own=0;
    for(const char *line=text;*line;){
        const char *nl=strchr(line,'\n');size_t n=nl?(size_t)(nl-line):strlen(line);
        if(n==strlen("tinkerglass-flat 1")&&!memcmp(line,"tinkerglass-flat 1",n))flat++;
        if(n>=8&&!memcmp(line,"version ",8)){
            if((n==strlen("version " BGL_CORE)&&!memcmp(line,"version " BGL_CORE,n))||
               (n==strlen("version v" BGL_CORE)&&!memcmp(line,"version v" BGL_CORE,n)))version++;
            else return 0;
        }
        if(n>=4&&!memcmp(line,"sdk ",4)){
            if(n==strlen("sdk 1.10.0")&&!memcmp(line,"sdk 1.10.0",n))sdk++;
            else return 0;
        }
        if(n>=15&&!memcmp(line,"mod background ",15)){
            if(n==strlen("mod background " BGL_BG_VERSION " mod")&&!memcmp(line,"mod background " BGL_BG_VERSION " mod",n))bg++;
            else return 0;
        }
        if(n>=strlen("mod " BGL_MOD_ID " ")&&!memcmp(line,"mod " BGL_MOD_ID " ",strlen("mod " BGL_MOD_ID " "))){
            if(n==strlen("mod " BGL_MOD_ID " " BGL_CURRENT_VER " mod")&&!memcmp(line,"mod " BGL_MOD_ID " " BGL_CURRENT_VER " mod",n))own++;
            else return 0;
        }
        line=nl?nl+1:line+n;
    }
    return flat==1&&version==1&&sdk==1&&bg==1&&own==1;
}
static int bgl_schema_ok(void){
    tgc_cfg_field f;
    if(tgc_cfg_field_get("background","picture",&f)!=1)return 0;
    return !strcmp(f.type,"enum")&&f.live&&!strcmp(f.def,"tinkerglass")&&
        !strcmp(f.opts,"tinkerglass|Aurora|Stars|Contours|My picture|DJI picture");
}
static int bgl_open_runtime(struct bgl_runtime *r){
    *r=(struct bgl_runtime){.cfg=-1,.bg=-1,.own=-1};
    const char *by=getenv("TG_LAUNCHED_BY"),*mod=getenv("TG_MOD_ID"),*data=getenv("TG_DATA_DIR");
    if(!by||strcmp(by,"menu")||!mod||strcmp(mod,BGL_MOD_ID)||!data)return -1;
    char curr[TGC_PATH_MAX],expected[TGC_PATH_MAX],p[TGC_PATH_MAX];
    tgc_join(curr,sizeof curr,TG_PATH_DATA_ROOT,"current");
    if(strcmp(curr,tgc_current_dir()))return -1;
    tgc_join(expected,sizeof expected,TG_PATH_DATA,BGL_MOD_ID);
    if(strcmp(data,expected))return -1;
    tgc_join(p,sizeof p,curr,"flat.index");
    int fd=open(p,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return -1;
    struct stat st;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>65535){close(fd);return -1;}
    size_t n=(size_t)st.st_size;char *text=calloc(1,n+1);
    if(!text){close(fd);return -1;}
    int ok=!bgl_all_read(fd,text,n)&&!memchr(text,0,n)&&bgl_index_ok(text);
    free(text);close(fd);
    if(!ok||!bgl_schema_ok())return -1;
    char cfg[TGC_PATH_MAX],bg[TGC_PATH_MAX];
    tgc_path(cfg,sizeof cfg,TG_PATH_CONFIG);
    tgc_join(bg,sizeof bg,TG_PATH_DATA,"background");
    r->cfg=open(cfg,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    r->bg=open(bg,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    r->own=open(expected,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(r->cfg<0||r->bg<0||r->own<0){bgl_runtime_close(r);return -1;}
    return 0;
}

