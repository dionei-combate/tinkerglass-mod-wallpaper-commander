/* Read-only compatibility gate for the 01.00.1500 versioned runtime.
 * The loader verifies the install index itself. We only accept the exact
 * audited core/SDK and dependency slots, never infer support from a version range.
 * No boot hooks, firmware writes, device calls, or fallback to a flat install. */
#ifndef WC_RUNTIME_1500_H
#define WC_RUNTIME_1500_H
#include "tg_contract.h"
#include "tgc.h"
#define BGL_CORE "0.5.0-dev-75583543"
#define BGL_BG_VERSION "4.8.0"
#define BGL_QOL_VERSION "0.4.0"
#define BGL_MOD_ID "wallpaper_commander"
#define BGL_CURRENT_VER "0.2.2"
#define WC_INDEX_MAX (256u*1024u)
static int wc_index_ok(const char *s,const char *dependency,const char *dep_version){
    char dep_line[96],dep_prefix[80];
    int a=snprintf(dep_line,sizeof dep_line,"mod %s %s mod",dependency,dep_version);
    int b=snprintf(dep_prefix,sizeof dep_prefix,"mod %s ",dependency);
    if(a<0||b<0||(size_t)a>=sizeof dep_line||(size_t)b>=sizeof dep_prefix)return 0;
    unsigned header=0,core=0,sdk=0,ident=0,own=0,dep=0,display=0,settings=0,lines=0;
    for(const char *p=s;*p;){
        const char *e=strchr(p,'\n');if(!e)return 0;
        size_t n=(size_t)(e-p);
        if(++lines>2048||n==0||n>512)return 0;
#define LINE(x) (n==sizeof(x)-1&&!memcmp(p,(x),sizeof(x)-1))
#define PREFIX(x) (n>=sizeof(x)-1&&!memcmp(p,(x),sizeof(x)-1))
        if(lines==1&&!LINE("tinkerglass-index 1"))return 0;
        if(PREFIX("tinkerglass-")) {if(!LINE("tinkerglass-index 1")||lines!=1)return 0;header++;}
        if(PREFIX("version ")){if(!LINE("version " BGL_CORE)&&!LINE("version v" BGL_CORE))return 0;core++;}
        if(PREFIX("sdk ")){if(!LINE("sdk 1.11.0"))return 0;sdk++;}
        if(PREFIX("id ")){if(n!=11)return 0;for(size_t k=3;k<n;k++)if(!((p[k]>='0'&&p[k]<='9')||(p[k]>='a'&&p[k]<='f')))return 0;ident++;}
        if(PREFIX("mod " BGL_MOD_ID " ")){if(!LINE("mod " BGL_MOD_ID " " BGL_CURRENT_VER " mod"))return 0;own++;}
        if(n>=(size_t)b&&!memcmp(p,dep_prefix,(size_t)b)){if(n!=(size_t)a||memcmp(p,dep_line,n))return 0;dep++;}
        if(PREFIX("mod core.display ")){if(!LINE("mod core.display 1.2.0 core"))return 0;display++;}
        if(PREFIX("mod core.settings ")){if(!LINE("mod core.settings 1.10.0 core"))return 0;settings++;}
#undef PREFIX
#undef LINE
        p=e+1;
    }
    return header==1&&core==1&&sdk==1&&ident==1&&own==1&&dep==1&&display==1&&settings==1;
}
static int wc_same_dir(const struct stat *a,const struct stat *b){
    return S_ISDIR(a->st_mode)&&S_ISDIR(b->st_mode)&&a->st_dev==b->st_dev&&a->st_ino==b->st_ino;
}
static int wc_current_matches(int fd){
    struct stat selected,now; char curr[TGC_PATH_MAX];
    tgc_path(curr,sizeof curr,TG_PATH_CURRENT);
    return !fstat(fd,&selected)&&!stat(curr,&now)&&wc_same_dir(&selected,&now);
}
/* Do not follow redirected configuration or data paths. */
static int wc_open_owned_dir(const char *path){
    char *resolved=realpath(path,NULL);
    if(!resolved)return -1;
    int same=!strcmp(resolved,path);
    free(resolved);if(!same)return -1;
    int fd=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return -1;
    struct stat a,b;
    if(fstat(fd,&a)||lstat(path,&b)||!wc_same_dir(&a,&b)){close(fd);return -1;}
    return fd;
}
static int wc_open_verified_index(const char *dependency,const char *dep_version,char expected[TGC_PATH_MAX]){
    const char *by=getenv("TG_LAUNCHED_BY"),*mod=getenv("TG_MOD_ID"),*data=getenv("TG_DATA_DIR");
    if(!by||strcmp(by,"menu")||!mod||strcmp(mod,BGL_MOD_ID)||!data)return -1;
    if(strcmp(TG_PATH_CURRENT,tgc_current_dir()))return -1;
    tgc_join(expected,TGC_PATH_MAX,TG_PATH_DATA,BGL_MOD_ID);
    if(strcmp(data,expected))return -1;
    char curr[TGC_PATH_MAX];tgc_path(curr,sizeof curr,TG_PATH_CURRENT);
    /* current is the SDK's versioned directory symlink; only the index itself must not be a symlink. */
    int dir=open(curr,O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(dir<0)return -1;
    int fd=openat(dir,TG_FILE_INDEX,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0){close(dir);return -1;}
    struct stat st,after;int ok=0;
    if(!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_size>0&&(uint64_t)st.st_size<=WC_INDEX_MAX){
        size_t n=(size_t)st.st_size;char *s=calloc(1,n+1);
        if(s&&!bgl_all_read(fd,s,n)&&!fstat(fd,&after)&&bgl_same_revision(&st,&after)&&!memchr(s,0,n))
            ok=wc_index_ok(s,dependency,dep_version);
        free(s);
    }
    close(fd);
    if(!ok||!wc_current_matches(dir)){close(dir);return -1;}
    return dir;
}
#endif
